-- Dice for TesseraOS: D&D and Daggerheart on the Cardputer (the rules: dice.lua).
--
-- Main screen: the die (or the dice) on the left, the total on the right, the die types at the
-- bottom. ok / space rolls; , / change the die, ; . how many dice, + - the modifier, m the roll
-- (normal, advantage, disadvantage, Daggerheart...). A digit or d starts typing a roll ("3d6+2").
-- s saves the roll, l the saved rolls, h the history, c ability scores, i statistics, ? the keys.
--
-- Memory: this file and dice.lua stay loaded; the other screens (typing.lua, lists.lua, abil.lua,
-- stats.lua, help.lua) are loaded when they open and freed when they close.
if not gfx.poly then
  -- gfx.poly and require came after TesseraOS 0.1.8
  function draw()
    gfx.clear()
    gfx.box(12, 30, 216, sys.lang() == "it" and "Questa app richiede una versione più nuova di TesseraOS: apri Aggiornamenti."
      or "This app needs a newer TesseraOS: open Updates.", gfx.TEXT, "m", 4)
  end
  return
end

local D = require("dice")
local IT = sys.lang() == "it"

local S = {
  roll = {"ok lancia · ? tasti", "ok rolls · ? keys"},
  mode = {{"", ""}, {"VANT.", "ADV"}, {"SVANT.", "DIS"}, {"DH", "DH"}, {"DH +d6", "DH +d6"}, {"DH -d6", "DH -d6"}},
  nat20 = {"20 NATURALE!", "NATURAL 20!"},
  nat1 = {"1 naturale", "Natural 1"},
  hope = {"con Speranza", "with Hope"},
  fear = {"con Paura", "with Fear"},
  crit = {"CRITICO!", "CRITICAL!"},
  hope_l = {"Speranza", "Hope"},
  fear_l = {"Paura", "Fear"},
  reset = {"Di nuovo d20", "Back to d20"},
}
local function t(k) return S[k][IT and 1 or 2] end

local GOLD, PURPLE = gfx.rgb(255, 194, 77), gfx.rgb(176, 124, 255)

-- what the other screens share with this one
-- history: the last rolls as lines of history.txt ("spec|result|hh:mm"), the newest first
-- (tables would take about 1 KB a roll)
local st = {spec = D.spec(1, 20), history = {}, stats = D.stats_new(), HIST_MAX = 30}
local ctx = {D = D, IT = IT, st = st, GOLD = GOLD, PURPLE = PURPLE, SAVED_MAX = 24}
function ctx.mode_tag(sp) return S.mode[sp.mode + 1][IT and 1 or 2] end

local last, last_spec, stale = nil, nil, false
local unsaved = 0
local module                    -- the screen of another file, when one is open: {draw, key, fps}
local anim = 0                  -- ms left of the roll animation
local ANIM_MS = 650
local shown = {}                -- values shown while the dice tumble

--[[ files ]]

local function load_all()
  local s = D.decode(fs.read("state.txt") or "")
  if s then st.spec = s end
  for line in (fs.read("history.txt") or ""):gmatch("[^\n]+") do
    if #st.history < st.HIST_MAX and line:match("^[^|]*|[^|]*|[^|]*$") then st.history[#st.history + 1] = line end
  end
  st.stats = D.stats_decode(fs.read("stats.txt") or "")
end

function ctx.save_history()
  fs.write("history.txt", table.concat(st.history, "\n"))
  fs.write("stats.txt", D.stats_encode(st.stats))
  fs.write("state.txt", D.encode(st.spec))
  unsaved = 0
end

function init()
  load_all()
  app.fps(2)
end

function quit() ctx.save_history() end

--[[ the other screens ]]

-- name.lua of the app folder, run with (ctx, ...): it returns {draw = f, key = f, fps = n}.
-- Not kept by require: closed, it is garbage.
local function open(name, ...)
  local f, err = load(fs.read(name .. ".lua") or "", "@" .. name .. ".lua")
  if not f then error(err, 0) end
  module = f(ctx, ...)
  app.fps(module.fps or 2)
end

function ctx.close()
  module = nil
  app.fps(2)
  collectgarbage()
end

--[[ rolling ]]

local tumble

function ctx.roll(sp)
  if sp then st.spec = D.clamp(sp) end
  last_spec = D.clamp(st.spec)
  last = D.roll(last_spec)
  stale = false
  local tm = sys.time()
  table.insert(st.history, 1, D.encode(last_spec) .. "|" .. D.encode_result(last) .. "|" ..
    (tm.valid and string.format("%02d:%02d", tm.hour, tm.min) or ""))
  while #st.history > st.HIST_MAX do table.remove(st.history) end
  D.stats_add_roll(st.stats, last_spec, last)
  unsaved = unsaved + 1
  if unsaved >= 10 then ctx.save_history() end
  if module then ctx.close() end
  anim = ANIM_MS
  tumble()
  app.fps(30)
end

local function changed()
  if last then stale = true end
end

local function type_index()
  for i, k in ipairs(D.TYPES) do if k == st.spec.sides then return i end end
  return 6
end
ctx.type_index = type_index

-- the faces tumble until the last moments of the animation
function tumble()
  shown = {}
  for i, v in ipairs(last.vals) do
    local k = D.is_dh(last_spec) and (i <= 2 and 12 or 6) or last_spec.sides
    shown[i] = anim > 120 and math.random(k) or v
  end
end

function update(dt)
  if anim <= 0 then return end
  anim = anim - dt
  if anim <= 0 then
    anim = 0
    app.fps(2)
    return
  end
  tumble()
end

--[[ the shapes of the dice: points on a unit circle, rotated and scaled ]]

local function regular(n, r, a0)
  local p = {}
  for i = 0, n - 1 do
    local a = a0 + i * 2 * math.pi / n
    p[#p + 1] = math.cos(a) * r
    p[#p + 1] = math.sin(a) * r
  end
  return p
end

local UP = -math.pi / 2
local SHAPES = {
  [4] = {out = regular(3, 1.08, UP), inner = {0, 0, 0, -1.08, 0, 0, 0.935, 0.54, 0, 0, -0.935, 0.54}, ty = 0.2},
  [6] = {out = {-0.62, -0.78, 0.62, -0.78, 0.78, -0.62, 0.78, 0.62, 0.62, 0.78, -0.62, 0.78, -0.78, 0.62, -0.78, -0.62},
         inner = {}, ty = 0},
  [8] = {out = {0, -1, 0.86, 0, 0, 1, -0.86, 0}, inner = {-0.86, 0, 0.86, 0}, ty = 0},
  [10] = {out = {0, -1, 0.95, -0.12, 0.62, 0.52, 0, 0.98, -0.62, 0.52, -0.95, -0.12},
          inner = {-0.95, -0.12, 0, 0.36, 0.95, -0.12, 0, 0.36, 0, 0.36, 0, 0.98}, ty = -0.12},
  [12] = {out = regular(10, 1, UP), inner = {}, ty = 0, penta = true},
  [20] = {out = regular(6, 1, UP), inner = {}, ty = 0.08, tri = true},
}
SHAPES[100] = SHAPES[10]
SHAPES[2] = SHAPES[6]

-- the inner lines (x0, y0, x1, y1 one after the other) of the d12 and the d20, made once
do
  local function add(sh, x0, y0, x1, y1)
    local l = sh.inner
    l[#l + 1] = x0; l[#l + 1] = y0; l[#l + 1] = x1; l[#l + 1] = y1
  end
  local p = regular(5, 0.56, UP)
  local o = SHAPES[12].out
  for i = 0, 4 do
    local j = (i + 1) % 5
    add(SHAPES[12], p[2 * i + 1], p[2 * i + 2], p[2 * j + 1], p[2 * j + 2])
    add(SHAPES[12], p[2 * i + 1], p[2 * i + 2], o[4 * i + 1], o[4 * i + 2])
  end
  -- the d20: a triangle in the middle, each corner joined to three corners of the hexagon
  -- (triangle: 0 top, 1 lower right, 2 lower left; hexagon: 0 top, then clockwise)
  local tr = regular(3, 0.6, UP)
  local h = SHAPES[20].out
  local link = {{0, 0}, {0, 1}, {0, 5}, {1, 1}, {1, 2}, {1, 3}, {2, 3}, {2, 4}, {2, 5}}
  for i = 0, 2 do
    local j = (i + 1) % 3
    add(SHAPES[20], tr[2 * i + 1], tr[2 * i + 2], tr[2 * j + 1], tr[2 * j + 2])
  end
  for _, l in ipairs(link) do
    local k, v = l[1], l[2]
    add(SHAPES[20], tr[2 * k + 1], tr[2 * k + 2], h[2 * v + 1], h[2 * v + 2])
  end
end

local function transform(pts, cx, cy, r, a)
  local c, s = math.cos(a), math.sin(a)
  local out = {}
  for i = 1, #pts, 2 do
    local x, y = pts[i], pts[i + 1]
    out[i] = cx + (x * c - y * s) * r
    out[i + 1] = cy + (x * s + y * c) * r
  end
  return out
end

local function die(sides, cx, cy, r, value, fill, angle)
  local sh = SHAPES[sides] or SHAPES[6]
  local a = angle or 0
  gfx.poly(transform(sh.out, cx + 2, cy + 3, r, a), gfx.mix(gfx.BG, 0, 120))   -- shadow
  gfx.poly(transform(sh.out, cx, cy, r, a), fill)
  local line = gfx.mix(fill, gfx.BG, 70)
  local p = transform(sh.inner, cx, cy, r, a)
  for i = 1, #p, 4 do
    gfx.line(math.floor(p[i] + 0.5), math.floor(p[i + 1] + 0.5), math.floor(p[i + 2] + 0.5), math.floor(p[i + 3] + 0.5), line)
  end
  if value then
    local s = tostring(value)
    local f = (r >= 30 and #s <= 2) and "xl" or (r >= 18 and #s <= 2 or r >= 30) and "l" or "b"
    local ty = cy + (sh.ty or 0) * r - gfx.fonth(f) // 2
    -- a dark ring under the digits keeps them readable on every die
    gfx.text(cx, ty, s, gfx.mix(gfx.BG, fill, 40), f, "center")
  end
end

--[[ main screen ]]

function ctx.result_color(r)
  if r.dh == "hope" then return GOLD end
  if r.dh == "fear" then return PURPLE end
  if r.crit then return gfx.OK end
  if r.fumble then return gfx.ERR end
  return gfx.TEXT
end

local function die_color(r, sp)
  if not r or anim > 0 then return gfx.ACC end
  if r.crit and sp.sides == 20 then return gfx.OK end
  if r.fumble then return gfx.ERR end
  return gfx.ACC
end

local function draw_dice_area()
  local sp = last_spec or st.spec
  local r = last
  local spin = anim > 0 and (anim / ANIM_MS) ^ 2 * 9 or 0
  local vals = (anim > 0 and #shown > 0) and shown or (r and r.vals) or {}
  if D.is_dh(sp) and (r or anim > 0) then
    local hv, fv = vals[1], vals[2]
    local crit = r and r.dh == "crit" and anim <= 0
    die(12, 22, 40, 20, hv or "?", crit and gfx.OK or GOLD, spin)
    die(12, 66, 40, 20, fv or "?", crit and gfx.OK or PURPLE, -spin)
    gfx.text(22, 64, t("hope_l"), GOLD, "s", "center")
    gfx.text(66, 64, t("fear_l"), PURPLE, "s", "center")
    if vals[3] then
      gfx.rrect(32, 78, 24, 16, 4, gfx.PANEL)
      gfx.text(44, 80, (sp.mode == D.DH_ADV and "+" or "-") .. vals[3], gfx.TEXT, "s", "center")
    end
    return
  end
  if #vals == 0 then
    local preview = D.is_dh(st.spec) and 12 or st.spec.sides
    die(preview, 44, 46, 36, "?", gfx.mix(gfx.BG, gfx.ACC, 150), 0)
    return
  end
  local single = sp.count == 1
  if single then
    -- one die: big, the value that counts (with advantage the other one is in the breakdown)
    local kept_v
    for i, v in ipairs(vals) do
      if (r and r.kept[i]) or (anim > 0 and i == 1) then kept_v = v end
    end
    local fill = die_color(r, sp)
    if stale then fill = gfx.mix(gfx.BG, fill, 110) end
    die(sp.sides, 44, 46, 36, kept_v, fill, spin)
    return
  end
  -- many dice: chips in a grid, the ones that do not count dimmed
  local n = #vals
  local cols = n <= 4 and 2 or n <= 9 and 3 or n <= 16 and 4 or n <= 25 and 5 or 7
  local cell = 88 // cols
  local rows = (n + cols - 1) // cols
  local y0 = math.max(0, (92 - rows * cell) // 2)
  local font = cell >= 40 and "l" or cell >= 22 and "b" or "s"
  for i, v in ipairs(vals) do
    local x = ((i - 1) % cols) * cell
    local y = y0 + ((i - 1) // cols) * cell
    local keep = anim > 0 or (r and r.kept[i])
    local c = keep and die_color(r, sp) or gfx.PANEL
    if stale and keep then c = gfx.mix(gfx.BG, c, 110) end
    gfx.rrect(x + 1, y + 1, cell - 3, cell - 3, math.max(3, cell // 6), c)
    gfx.text(x + (cell - 2) // 2, y + (cell - 2 - gfx.fonth(font)) // 2, tostring(v), keep and gfx.BG or gfx.DIM, font, "center")
  end
end

local function draw_strip()
  local dh = D.is_dh(st.spec)
  local x = 2
  for i, k in ipairs(D.TYPES) do
    local w = k == 100 and 36 or (k >= 10 and 33 or 30)
    local sel = not dh and k == st.spec.sides
    gfx.rrect(x, 99, w, 16, 5, sel and gfx.ACC or gfx.PANEL)
    gfx.text(x + w // 2, 101, "d" .. k, sel and gfx.BG or (dh and gfx.LINE or gfx.DIM), "s", "center")
    x = x + w + 2
  end
end

local function draw_main()
  gfx.clear()
  draw_dice_area()
  local X = 96
  -- what the next roll is
  local f = D.format(st.spec)
  local x = gfx.text(X, 0, f, gfx.TEXT, "b")
  local tag = ctx.mode_tag(st.spec)
  if tag ~= "" then
    local w = gfx.textw(tag, "s") + 8
    local c = st.spec.mode == D.ADV and gfx.OK or st.spec.mode == D.DIS and gfx.ERR or GOLD
    gfx.rrect(x + 5, 1, w, 13, 4, c)
    gfx.text(x + 9, 2, tag, gfx.BG, "s")
  end
  gfx.rect(X, 17, gfx.W - X - 4, 1, gfx.LINE)
  if anim > 0 then
    gfx.text(X, 22, "...", gfx.DIM, "xl")
  elseif last then
    local c = stale and gfx.DIM or ctx.result_color(last)
    gfx.text(X, 20, tostring(last.total), c, "xl")
    local b = D.breakdown(last)
    if last_spec.mod ~= 0 then b = b .. string.format("  %+d", last_spec.mod) end
    if stale then b = D.format(last_spec) .. ": " .. b end
    gfx.box(X, 54, gfx.W - X - 4, b, gfx.DIM, "s", 2)
    local note
    if last.dh == "crit" then note = t("crit")
    elseif last.dh == "hope" then note = t("hope")
    elseif last.dh == "fear" then note = t("fear")
    elseif last.crit and last_spec.sides == 20 then note = t("nat20")
    elseif last.fumble then note = t("nat1") end
    if note and not stale then gfx.text(X, 80, note, ctx.result_color(last), "b") end
  else
    gfx.text(X, 20, "?", gfx.LINE, "xl")
    gfx.box(X, 56, gfx.W - X - 4, t("roll"), gfx.DIM, "s", 2)
  end
  draw_strip()
end

ctx.draw_main = draw_main

function draw()
  if module then module.draw() else draw_main() end
end

local function key_main(k, nav)
  local spec = st.spec
  if nav == "ok" or k == "enter" then ctx.roll(); return true end
  if k:match("^%d$") or k == "d" or k == "D" then open("typing", k:lower()); return true end
  local dh = D.is_dh(spec)
  if nav == "left" or nav == "right" then
    local i = type_index() + (nav == "right" and 1 or -1)
    if dh then spec.mode = D.NORMAL; i = type_index() end
    spec.sides = D.TYPES[(i - 1) % #D.TYPES + 1]
  elseif nav == "up" or nav == "down" then
    local d = nav == "up" and 1 or -1
    if dh then spec.mod = spec.mod + d else spec.count = spec.count + d end
  elseif k == "+" or k == "=" then spec.mod = spec.mod + 1
  elseif k == "-" or k == "_" then spec.mod = spec.mod - 1
  elseif k == "m" or k == "M" then spec.mode = (spec.mode + 1) % D.MODES
  elseif k == "delete" then spec = D.spec(1, 20); app.toast(t("reset"))
  elseif k == "s" or k == "S" then open("name"); return true
  elseif k == "l" or k == "L" then open("lists", "saved"); return true
  elseif k == "h" or k == "H" then open("lists", "history"); return true
  elseif k == "c" or k == "C" then open("abil"); return true
  elseif k == "i" or k == "I" then open("stats"); return true
  elseif k == "?" then open("help"); return true
  else return false end
  st.spec = D.clamp(spec)
  changed()
  return true
end

function key(k, nav)
  if module then return module.key(k, nav) end
  return key_main(k, nav)
end
