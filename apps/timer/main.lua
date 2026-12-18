-- Stopwatch and timer for TesseraOS.
-- tab (or , /) switches between the two; ok starts and stops; del resets.
-- Stopwatch: l marks a lap. Timer: ; . add or take a minute, fn+; fn+. ten seconds.
local IT = sys.lang() == "it"
local mode = 1                      -- 1 stopwatch, 2 timer
-- stopwatch
local sw_run, sw_start, sw_acc, laps = false, 0, 0, {}
-- timer
local tm_set, tm_left, tm_run, tm_end, ringing, ring_t = 5 * 60000, 5 * 60000, false, 0, false, 0

local function txt(it, en) return IT and it or en end

local function sw_now()
  return sw_acc + (sw_run and (sys.millis() - sw_start) or 0)
end

local function fmt(ms, tenths)
  local s = ms // 1000
  local h, m, sec = s // 3600, (s // 60) % 60, s % 60
  local out = h > 0 and string.format("%d:%02d:%02d", h, m, sec) or string.format("%02d:%02d", m, sec)
  if tenths then out = out .. "." .. (ms // 100) % 10 end
  return out
end

function init() app.fps(10) end

local function sw_key(k, nav)
  if nav == "ok" or k == "enter" then
    if sw_run then sw_acc = sw_now(); sw_run = false
    else sw_start = sys.millis(); sw_run = true end
  elseif k == "l" or k == "L" then
    if sw_run then table.insert(laps, 1, sw_now()); if #laps > 30 then table.remove(laps) end end
  elseif k == "backspace" or k == "delete" then
    if sw_run or sw_acc == 0 then return false end
    sw_acc, laps = 0, {}
  else
    return false
  end
  return true
end

local function tm_key(k, nav)
  if ringing then ringing = false; app.awake(false); tm_left = tm_set; return true end
  if nav == "ok" or k == "enter" then
    if tm_run then tm_left = tm_end - sys.millis(); tm_run = false
    elseif tm_left > 0 then tm_end = sys.millis() + tm_left; tm_run = true end
  elseif k == "backspace" or k == "delete" then
    if tm_run or tm_left == tm_set then return false end
    tm_left = tm_set
  elseif not tm_run and (nav == "up" or nav == "down" or k == "up" or k == "down") then
    local step = (k == "up" or k == "down") and 10000 or 60000
    local d = (nav == "up" or k == "up") and step or -step
    tm_set = math.max(10000, math.min(99 * 60000, tm_set + d))
    tm_left = tm_set
  else
    return false
  end
  return true
end

function key(k, nav)
  if k == "tab" or nav == "left" or nav == "right" then
    if not ringing then mode = 3 - mode end
    return true
  end
  if mode == 1 then return sw_key(k, nav) end
  return tm_key(k, nav)
end

function update()
  if tm_run then
    tm_left = tm_end - sys.millis()
    if tm_left <= 0 then
      tm_left, tm_run, ringing, ring_t = 0, false, true, sys.millis()
      app.awake(true)   -- the screen comes on and stays on while it rings
      app.toast(txt("Tempo scaduto!", "Time is up!"))
    end
  end
end

local function tabs(flash)
  local names = {txt("Cronometro", "Stopwatch"), txt("Timer", "Timer")}
  local x = 8
  for i, n in ipairs(names) do
    local w = gfx.textw(n, "b") + 16
    if i == mode then gfx.rrect(x, 3, w, 17, 6, gfx.ACC) end
    gfx.text(x + 8, 5, n, (i == mode or flash) and gfx.BG or gfx.DIM, "b")
    x = x + w + 4
  end
end

function draw()
  local flash = ringing and ((sys.millis() - ring_t) // 400) % 2 == 0
  gfx.clear(flash and gfx.ACC or gfx.BG)
  tabs(flash)
  if mode == 1 then
    local t = sw_now()
    gfx.text(gfx.W // 2, 28, fmt(t, true), sw_run and gfx.TEXT or gfx.DIM, "xl", "center")
    local y = 66
    for i = 1, math.min(2, #laps) do
      local n = #laps - i + 1
      local split = laps[i] - (laps[i + 1] or 0)
      gfx.text(16, y, txt("Giro ", "Lap ") .. n, gfx.DIM, "m")
      gfx.text(gfx.W - 16, y, "+" .. fmt(split, true) .. "   " .. fmt(laps[i], true), gfx.TEXT, "m", "right")
      y = y + 16
    end
    gfx.text(gfx.W // 2, 102, sw_run and txt("ok ferma · l giro", "ok stops · l lap")
      or txt("ok avvia · del azzera · tab timer", "ok starts · del resets · tab timer"), gfx.DIM, "s", "center")
  else
    local c = flash and gfx.BG or (tm_run and gfx.TEXT or gfx.ACC2)
    gfx.text(gfx.W // 2, 30, fmt(math.max(0, tm_left) + 999), c, "xl", "center")
    local p = tm_set > 0 and (tm_set - tm_left) / tm_set or 0
    gfx.rrect(20, 74, gfx.W - 40, 6, 3, flash and gfx.BG or gfx.PANEL)
    if p > 0 then gfx.rrect(20, 74, math.max(6, (gfx.W - 40) * p), 6, 3, flash and gfx.BG or gfx.ACC) end
    local hint
    if ringing then hint = txt("un tasto qualsiasi per fermare", "any key to stop")
    elseif tm_run then hint = txt("ok pausa", "ok pauses")
    else hint = txt("; . minuti · fn+; fn+. 10 s · ok avvia", "; . minutes · fn+; fn+. 10 s · ok starts") end
    gfx.text(gfx.W // 2, 102, hint, flash and gfx.BG or gfx.DIM, "s", "center")
  end
end
