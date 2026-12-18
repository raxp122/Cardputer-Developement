-- Calculator for TesseraOS: type an expression, ok computes it.
-- del deletes, fn+del clears, fn+; recalls the last one, ` leaves. "ans" is the last result.
local IT = sys.lang() == "it"
local expr, history, last_expr, ans = "", {}, "", 0

local function txt(it, en) return IT and it or en end

-- what an expression can use: numbers, + - * / ^ % ( ) and these names
local env = {
  pi = math.pi, e = math.exp(1),
  sqrt = math.sqrt, abs = math.abs, floor = math.floor, ceil = math.ceil,
  sin = math.sin, cos = math.cos, tan = math.tan, asin = math.asin, acos = math.acos, atan = math.atan,
  log = function(x, b) return math.log(x, b) end, ln = math.log, log10 = function(x) return math.log(x, 10) end,
  exp = math.exp, rad = math.rad, deg = math.deg, min = math.min, max = math.max,
}

local function fmt(v)
  if type(v) ~= "number" then return nil end
  if v ~= v then return txt("non è un numero", "not a number") end
  if v == math.huge or v == -math.huge then return txt("infinito", "infinity") end
  if math.type(v) == "integer" or (v == math.floor(v) and math.abs(v) < 1e15) then
    return string.format("%d", math.floor(v))
  end
  local s = string.format("%.10g", v)
  return s
end

local function compute()
  if expr == "" then return end
  -- every number as a decimal one: integers in Lua would wrap around past 2^63
  local src = expr:gsub(",", "."):gsub("%f[%w.](%d+)%f[^%w.]", "%1.0")
  env.ans = ans
  local f = load("return " .. src, "=", "t", env)
  local ok, v = false, nil
  if f then ok, v = pcall(f) end
  local shown = ok and fmt(v)
  if shown then
    if type(v) == "number" then ans = v end
    table.insert(history, {expr, shown, true})
    last_expr = expr
    expr = ""
  else
    table.insert(history, {expr, txt("errore", "error"), false})
  end
  while #history > 3 do table.remove(history, 1) end
end

function init()
  app.fps(2)   -- only for the cursor
end

local ALLOWED = "0123456789+-*/^%().,abcdefghijklmnopqrstuvwxyz "
function key(k, nav)
  if k == "enter" then compute(); return true end
  if k == "backspace" then
    if expr == "" then return false end   -- an empty line: del leaves, like ` does
    expr = expr:sub(1, -2)
    return true
  end
  if k == "delete" then expr = ""; history = {}; return true end
  if k == "up" then expr = last_expr; return true end
  if #k == 1 and ALLOWED:find(k, 1, true) and #expr < 60 then
    expr = expr .. k
    return true
  end
  if #k == 1 and k:match("%u") then expr = expr .. k:lower(); return true end
  return false
end

local blink = true
function update() blink = not blink end

function draw()
  gfx.clear(gfx.BG)
  local y = 4
  for _, h in ipairs(history) do
    local e = h[1]
    local r = "= " .. h[2]
    local rw = gfx.textw(r, "b")
    -- a long expression is cut on the left
    local room = gfx.W - 20 - rw
    while #e > 1 and gfx.textw(e, "m") > room do e = e:sub(2) end
    gfx.text(8, y, e, gfx.DIM, "m")
    gfx.text(gfx.W - 8, y, r, h[3] and gfx.ACC2 or gfx.ERR, "b", "right")
    y = y + 18
  end
  -- the line being typed, right aligned, its end always visible
  gfx.rrect(4, 60, gfx.W - 8, 32, 8, gfx.PANEL)
  local s = expr
  while #s > 1 and gfx.textw(s, "l") > gfx.W - 30 do s = s:sub(2) end
  local x = gfx.text(gfx.W - 16, 66, s, gfx.TEXT, "l", "right")
  if blink then gfx.rect(x + 2, 66, 2, gfx.fonth("l"), gfx.ACC) end
  gfx.text(gfx.W // 2, 100, txt("ok calcola · del cancella · fn+del azzera · ans",
    "ok computes · del deletes · fn+del clears · ans"), gfx.DIM, "s", "center")
end
