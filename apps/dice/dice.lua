-- dice.lua - the rules of the dice, without screen or files (tests/test_dice.lua covers them).
-- The same rules as the dice of AmuletOS (raxp122/ESP32-S3-1.75inch-Amoled-GPS-Gadget, core.c).
--
-- A roll ("spec"): count dice with `sides` faces, plus a modifier. Advantage / disadvantage roll
-- every die twice and keep the higher / lower one (for 1d20 it is the D&D rule). drop drops that
-- many of the lowest kept dice (ability scores: 4d6, keep the 3 highest).
-- Daggerheart: Hope and Fear d12; the higher one names the outcome, doubles are a critical;
-- advantage adds a d6, disadvantage takes one away.
local M = {}

M.TYPES = {4, 6, 8, 10, 12, 20, 100}
M.MAX = 20                                   -- dice in one roll
M.NORMAL, M.ADV, M.DIS, M.DH, M.DH_ADV, M.DH_DIS = 0, 1, 2, 3, 4, 5
M.MODES = 6

local function int(v, lo, hi, def)
  v = math.tointeger(tonumber(v)) or def
  if v < lo then return lo end
  if v > hi then return hi end
  return v
end

function M.clamp(s)
  s = s or {}
  local c = {
    count = int(s.count, 1, M.MAX, 1),
    sides = int(s.sides, 2, 100, 20),
    mod = int(s.mod, -99, 99, 0),
    mode = int(s.mode, 0, 99, 0),
    drop = int(s.drop, 0, M.MAX, 0),
  }
  if c.mode >= M.MODES then c.mode = M.NORMAL end
  if c.drop >= c.count then c.drop = 0 end
  return c
end

function M.spec(count, sides, mod, mode, drop)
  return M.clamp({count = count, sides = sides, mod = mod, mode = mode, drop = drop})
end

function M.is_dh(s) return s.mode >= M.DH end

function M.same(a, b)
  a, b = M.clamp(a), M.clamp(b)
  if M.is_dh(a) or M.is_dh(b) then return a.mode == b.mode and a.mod == b.mod end
  return a.count == b.count and a.sides == b.sides and a.mod == b.mod and a.mode == b.mode and a.drop == b.drop
end

-- rand(n): 1..n, uniform (math.random by default: Lua 5.4 has no modulo bias)
local function default_rand(n) return math.random(n) end

local function dh_roll(s, rand, r)
  r.hope, r.fear = rand(12), rand(12)
  r.vals, r.kept = {r.hope, r.fear}, {true, true}
  r.total = r.hope + r.fear + s.mod
  if s.mode ~= M.DH then
    r.d6 = rand(6)
    r.vals[3], r.kept[3] = r.d6, true
    r.total = r.total + (s.mode == M.DH_ADV and r.d6 or -r.d6)
  end
  r.dh = r.hope == r.fear and "crit" or (r.hope > r.fear and "hope" or "fear")
  r.crit = r.dh == "crit"
  return r
end

function M.roll(spec, rand)
  local s = M.clamp(spec)
  rand = rand or default_rand
  local r = {vals = {}, kept = {}, total = 0, crit = false, fumble = false, n20 = 0, n1 = 0, kept_n = 0}
  if M.is_dh(s) then return dh_roll(s, rand, r) end
  local pair = s.mode ~= M.NORMAL
  local n = 0
  for _ = 1, s.count do
    local a = rand(s.sides)
    n = n + 1
    r.vals[n], r.kept[n] = a, true
    if pair then
      local b = rand(s.sides)
      local keep_b = (s.mode == M.ADV and b > a) or (s.mode == M.DIS and b < a)
      n = n + 1
      r.vals[n], r.kept[n] = b, keep_b
      if keep_b then r.kept[n - 1] = false end
    end
  end
  for _ = 1, s.drop do
    local lo
    for i, v in ipairs(r.vals) do
      if r.kept[i] and (not lo or v < r.vals[lo]) then lo = i end
    end
    if lo then r.kept[lo] = false end
  end
  r.total = s.mod
  for i, v in ipairs(r.vals) do
    if r.kept[i] then
      r.total = r.total + v
      r.kept_n = r.kept_n + 1
      if s.sides == 20 and v == 20 then r.crit, r.n20 = true, r.n20 + 1 end
      if s.sides == 20 and v == 1 then r.fumble, r.n1 = true, r.n1 + 1 end
    end
  end
  if r.crit then r.fumble = false end   -- a 20 among the kept dice wins
  return r
end

-- "2d20+3", "d20", "4d6kh3", "2d12+d6-1"
function M.format(spec)
  local s = M.clamp(spec)
  local mod = s.mod ~= 0 and string.format("%+d", s.mod) or ""
  if M.is_dh(s) then
    return "2d12" .. (s.mode == M.DH_ADV and "+d6" or s.mode == M.DH_DIS and "-d6" or "") .. mod
  end
  local t = (s.count > 1 and s.count or "") .. "d" .. s.sides
  if s.drop > 0 then t = t .. "kh" .. (s.count - s.drop) end
  return t .. mod
end

-- the dice as text, the ones that do not count in brackets: "14 (9)"
function M.breakdown(r)
  local out = {}
  for i, v in ipairs(r.vals) do out[i] = r.kept[i] and tostring(v) or "(" .. v .. ")" end
  return table.concat(out, " ")
end

-- D&D: (score - 10) / 2, rounded down
function M.ability_mod(score) return (score - 10) // 2 end

-- six ability scores: 4d6, the lowest dropped
function M.abilities(rand)
  local out = {}
  for i = 1, 6 do
    local r = M.roll(M.spec(4, 6, 0, M.NORMAL, 1), rand)
    out[i] = {score = r.total, roll = r}
  end
  return out
end

-- a roll as one line of text and back ("2,20,3,1,0")
function M.encode(spec)
  local s = M.clamp(spec)
  return table.concat({s.count, s.sides, s.mod, s.mode, s.drop}, ",")
end

function M.decode(text)
  local c, sd, m, md, d = (text or ""):match("^(%-?%d+),(%-?%d+),(%-?%d+),(%-?%d+),(%-?%d+)$")
  if not c then return nil end
  return M.spec(tonumber(c), tonumber(sd), tonumber(m), tonumber(md), tonumber(d))
end

-- a result as text and back: "total;v1 v2 (v3);flags" (flags: c crit, f fumble, h/F/C Daggerheart)
function M.encode_result(r)
  local f = (r.crit and "c" or "") .. (r.fumble and "f" or "") ..
    (r.dh == "hope" and "h" or r.dh == "fear" and "F" or r.dh == "crit" and "C" or "")
  return r.total .. ";" .. M.breakdown(r) .. ";" .. f
end

function M.decode_result(text)
  local total, dice, f = (text or ""):match("^(%-?%d+);([^;]*);(%a*)$")
  if not total then return nil end
  local r = {total = tonumber(total), vals = {}, kept = {}, crit = f:find("c", 1, true) ~= nil,
             fumble = f:find("f", 1, true) ~= nil}
  r.dh = f:find("h", 1, true) and "hope" or f:find("F", 1, true) and "fear" or f:find("C", 1, true) and "crit" or nil
  for tok in dice:gmatch("%S+") do
    local v = tonumber(tok:match("%d+"))
    if v then r.vals[#r.vals + 1] = v; r.kept[#r.vals] = tok:sub(1, 1) ~= "(" end
  end
  return r
end

--[[ statistics: how many times every face of every die came up ]]

function M.stats_new()
  local st = {}
  for _, k in ipairs(M.TYPES) do
    st[k] = {}
    for v = 1, k do st[k][v] = 0 end
  end
  return st
end

function M.stats_add(st, sides, v)
  if st[sides] and st[sides][v] then st[sides][v] = st[sides][v] + 1 end
end

-- every die thrown counts (also the ones advantage drops), Daggerheart's d12 and d6
function M.stats_add_roll(st, spec, r)
  local s = M.clamp(spec)
  if M.is_dh(s) then
    M.stats_add(st, 12, r.hope)
    M.stats_add(st, 12, r.fear)
    if r.d6 then M.stats_add(st, 6, r.d6) end
    return
  end
  for _, v in ipairs(r.vals) do M.stats_add(st, s.sides, v) end
end

-- one line per die: "20:3 1 0 ..."
function M.stats_encode(st)
  local lines = {}
  for _, k in ipairs(M.TYPES) do lines[#lines + 1] = k .. ":" .. table.concat(st[k], " ") end
  return table.concat(lines, "\n") .. "\n"
end

function M.stats_decode(text)
  local st = M.stats_new()
  for k, list in (text or ""):gmatch("(%d+):([%d ]*)") do
    k = tonumber(k)
    if st[k] then
      local v = 0
      for c in list:gmatch("%d+") do
        v = v + 1
        if v <= k then st[k][v] = tonumber(c) end
      end
    end
  end
  return st
end

return M
