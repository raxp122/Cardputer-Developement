-- Tests of apps/dice/dice.lua (make -C tests runs them with the Lua of the firmware)
local D = require("dice")
D.parse = require("dparse").parse
local DS = require("dstats")

local checks, fails = 0, 0
local function check(cond, what)
  checks = checks + 1
  if not cond then
    fails = fails + 1
    print("FAIL " .. what)
  end
end
local function eq(a, b, what) check(a == b, (what or "") .. ": " .. tostring(a) .. " ~= " .. tostring(b)) end

-- dice that give the values of a list, in order
local function seq(list)
  local i = 0
  return function(n)
    i = i + 1
    local v = list[i]
    assert(v and v >= 1 and v <= n, "die " .. i .. " out of range")
    return v
  end
end

-- clamp
local s = D.clamp({count = 0, sides = 1, mod = 200, mode = 9, drop = 3})
eq(s.count, 1, "count min"); eq(s.sides, 2, "sides min"); eq(s.mod, 99, "mod max")
eq(s.mode, 0, "mode"); eq(s.drop, 0, "drop < count")
eq(D.clamp({count = 30}).count, 20, "count max")
eq(D.clamp(nil).sides, 20, "default d20")

-- format
eq(D.format(D.spec(1, 20)), "d20", "d20")
eq(D.format(D.spec(2, 6, 3)), "2d6+3", "2d6+3")
eq(D.format(D.spec(4, 6, -1, D.NORMAL, 1)), "4d6kh3-1", "kh")
eq(D.format(D.spec(1, 100)), "d100", "d100")
eq(D.format(D.spec(2, 12, 2, D.DH)), "2d12+2", "dh")
eq(D.format(D.spec(2, 12, 0, D.DH_ADV)), "2d12+d6", "dh adv")
eq(D.format(D.spec(2, 12, -1, D.DH_DIS)), "2d12-d6-1", "dh dis")

-- parse
local function p(t) local x = D.parse(t); return x and (D.format(x) .. "/" .. x.mode) or "nil" end
eq(p("d20"), "d20/0"); eq(p("2d6+3"), "2d6+3/0"); eq(p("3D8 - 1"), "3d8-1/0")
eq(p("d%"), "d100/0"); eq(p("4d6kh3"), "4d6kh3/0"); eq(p("4d6dl1"), "4d6kh3/0")
eq(p("d20adv"), "d20/1"); eq(p("d20 dis"), "d20/2"); eq(p("d20vantaggio"), "d20/1")
eq(p("d20svantaggio"), "d20/2"); eq(p("2d20+5 van"), "2d20+5/1")
eq(p("dh"), "2d12/3"); eq(p("dh+2"), "2d12+2/3"); eq(p("dh+d6"), "2d12+d6/4")
eq(p("dh-d6+1"), "2d12-d6+1/5"); eq(p("dh adv"), "2d12+d6/4")
eq(p(""), "nil"); eq(p("hello"), "nil"); eq(p("d1"), "nil"); eq(p("21d6"), "nil")
eq(p("d101"), "nil"); eq(p("4d6kh4"), "4d6/0"); eq(p("4d6kh0"), "nil"); eq(p("2d6+"), "nil")
eq(p("2d6+100"), "nil"); eq(p("2d6x"), "nil"); eq(p("dh+x"), "nil")

-- a normal roll
local r = D.roll(D.spec(2, 6, 3), seq({4, 5}))
eq(r.total, 12, "2d6+3"); eq(D.breakdown(r), "4 5", "breakdown"); eq(r.kept_n, 2, "kept")
-- d20: natural 20 and 1
r = D.roll(D.spec(1, 20), seq({20}))
check(r.crit and not r.fumble and r.n20 == 1, "nat 20")
r = D.roll(D.spec(1, 20), seq({1}))
check(r.fumble and not r.crit and r.n1 == 1, "nat 1")
r = D.roll(D.spec(2, 20), seq({20, 1}))
check(r.crit and not r.fumble, "a 20 among the kept dice wins")
r = D.roll(D.spec(1, 12), seq({1}))
check(not r.fumble, "a 1 on a d12 is not a fumble")
-- advantage / disadvantage
r = D.roll(D.spec(1, 20, 2, D.ADV), seq({7, 15}))
eq(r.total, 17, "adv keeps the higher"); eq(D.breakdown(r), "(7) 15", "adv breakdown")
r = D.roll(D.spec(1, 20, 0, D.ADV), seq({15, 7}))
eq(D.breakdown(r), "15 (7)", "adv first higher")
r = D.roll(D.spec(1, 20, 0, D.DIS), seq({15, 7}))
eq(r.total, 7, "dis keeps the lower")
r = D.roll(D.spec(1, 20, 0, D.DIS), seq({9, 9}))
eq(D.breakdown(r), "9 (9)", "equal: the first stays")
r = D.roll(D.spec(1, 20, 0, D.ADV), seq({1, 20}))
check(r.crit and not r.fumble, "adv: the dropped 1 does not count")
r = D.roll(D.spec(1, 20, 0, D.DIS), seq({1, 20}))
check(r.fumble and not r.crit, "dis: the dropped 20 does not count")
-- drop the lowest
r = D.roll(D.spec(4, 6, 0, D.NORMAL, 1), seq({3, 6, 1, 5}))
eq(r.total, 14, "4d6 drop lowest"); eq(D.breakdown(r), "3 6 (1) 5", "dropped in brackets")
r = D.roll(D.spec(4, 6, 0, D.NORMAL, 2), seq({2, 2, 6, 5}))
eq(r.total, 11, "drop two"); eq(D.breakdown(r), "(2) (2) 6 5", "two dropped")
-- Daggerheart
r = D.roll(D.spec(2, 12, 1, D.DH), seq({9, 4}))
eq(r.total, 14, "dh total"); eq(r.dh, "hope", "with hope"); check(not r.crit, "no crit")
r = D.roll(D.spec(2, 12, 0, D.DH), seq({3, 8}))
eq(r.dh, "fear", "with fear")
r = D.roll(D.spec(2, 12, 0, D.DH), seq({6, 6}))
check(r.dh == "crit" and r.crit, "doubles are a critical")
r = D.roll(D.spec(2, 12, 0, D.DH_ADV), seq({5, 4, 3}))
eq(r.total, 12, "dh adv adds the d6"); eq(r.d6, 3, "d6")
r = D.roll(D.spec(2, 12, 0, D.DH_DIS), seq({5, 4, 3}))
eq(r.total, 6, "dh dis takes it away")
-- the real random dice stay in range and use every face
local seen = {}
for _ = 1, 2000 do
  local v = D.roll(D.spec(1, 6)).total
  check(v >= 1 and v <= 6, "d6 in range")
  seen[v] = true
end
for v = 1, 6 do check(seen[v], "face " .. v .. " came up") end

-- ability scores
eq(D.ability_mod(10), 0, "mod 10"); eq(D.ability_mod(11), 0, "mod 11"); eq(D.ability_mod(18), 4, "mod 18")
eq(D.ability_mod(9), -1, "mod 9"); eq(D.ability_mod(8), -1, "mod 8"); eq(D.ability_mod(3), -4, "mod 3")
local ab = D.abilities(seq({6, 6, 6, 1, 1, 1, 1, 1, 2, 3, 4, 5, 6, 5, 4, 3, 1, 2, 3, 4, 6, 6, 6, 6}))
eq(#ab, 6, "six scores"); eq(ab[1].score, 18, "18"); eq(ab[2].score, 3, "3"); eq(ab[3].score, 12, "12")
eq(ab[4].score, 15, "15"); eq(ab[5].score, 9, "9"); eq(ab[6].score, 18, "18 again")

-- encode / decode
local sp = D.spec(4, 6, -2, D.DIS, 1)
check(D.same(D.decode(D.encode(sp)), sp), "spec round trip")
eq(D.decode("x"), nil, "bad spec")
eq(D.decode("1,20"), nil, "short spec")
check(D.same(D.spec(2, 12, 1, D.DH), D.spec(5, 4, 1, D.DH)), "dh ignores count and sides")
check(not D.same(D.spec(1, 20), D.spec(1, 20, 1)), "different mod")
r = D.roll(D.spec(1, 20, 0, D.ADV), seq({20, 3}))
local back = D.decode_result(D.encode_result(r))
eq(back.total, 20, "result total"); eq(D.breakdown(back), "20 (3)", "result dice"); check(back.crit, "crit kept")
r = D.roll(D.spec(2, 12, 0, D.DH), seq({2, 8}))
eq(D.decode_result(D.encode_result(r)).dh, "fear", "dh kept")
eq(D.decode_result("garbage"), nil, "bad result")
eq(D.decode_result("-3;1 (2);").total, -3, "negative total")

-- statistics
local st = D.stats_new()
eq(DS.count(st, 0), 0, "empty"); eq(DS.mean(st, 20), 0, "empty mean")
eq(DS.luck(st), 50, "no rolls: average luck"); eq(DS.fair_p(st, 20), -1, "too few")
D.stats_add_roll(st, D.spec(1, 20, 0, D.ADV), D.roll(D.spec(1, 20, 0, D.ADV), seq({20, 3})))
eq(DS.count(st, 20), 2, "adv counts both dice")
check(DS.luck(st) > 50, "20 + 3 on d20 is above average")
D.stats_add_roll(st, D.spec(2, 12, 0, D.DH_ADV), D.roll(D.spec(2, 12, 0, D.DH_ADV), seq({1, 2, 3})))
eq(DS.count(st, 12), 2, "dh d12"); eq(DS.count(st, 6), 1, "dh d6"); eq(DS.count(st, 0), 5, "all")
eq(DS.mean(st, 20), 11.5, "mean")
local st2 = D.stats_decode(D.stats_encode(st))
eq(st2[20][20], 1, "stats round trip"); eq(st2[12][2], 1, "stats round trip d12")
-- fairness: an even die passes, a loaded one does not
local even, loaded = D.stats_new(), D.stats_new()
for v = 1, 6 do even[6][v] = 50; loaded[6][v] = v == 6 and 150 or 30 end
check(DS.fair_p(even, 6) > 0.5, "even faces look fair")
check(DS.fair_p(loaded, 6) < 0.001, "a loaded die is caught")
check(math.abs(DS.normal_cdf(0) - 0.5) < 1e-6 and math.abs(DS.normal_cdf(1) - 0.8413) < 1e-3, "normal cdf")

print(string.format("dice: %d checks, %d failed", checks, fails))
if fails > 0 then error("dice tests failed") end
