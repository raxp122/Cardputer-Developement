-- 2048 for TesseraOS: ; . , / (or fn + arrows) slide, n new game, ` leaves (the game is kept).
local IT = sys.lang() == "it"
local N, T, G = 4, 25, 3          -- tiles per side, tile size, gap
local BX, BY = 8, 0               -- board
local grid, score, best, won, over, keep_going

local function txt(it, en) return IT and it or en end

local COLORS = {
  [2] = gfx.rgb(70, 74, 88), [4] = gfx.rgb(88, 92, 110), [8] = gfx.rgb(232, 140, 60),
  [16] = gfx.rgb(240, 115, 55), [32] = gfx.rgb(245, 90, 70), [64] = gfx.rgb(240, 60, 50),
  [128] = gfx.rgb(236, 200, 80), [256] = gfx.rgb(236, 190, 60), [512] = gfx.rgb(230, 180, 40),
  [1024] = gfx.rgb(64, 196, 190), [2048] = gfx.rgb(92, 206, 128),
}

local function add_tile()
  local free = {}
  for i = 1, N * N do if grid[i] == 0 then free[#free + 1] = i end end
  if #free > 0 then grid[free[math.random(#free)]] = math.random(10) == 1 and 4 or 2 end
end

local function can_move()
  for y = 0, N - 1 do
    for x = 0, N - 1 do
      local v = grid[y * N + x + 1]
      if v == 0 then return true end
      if x < N - 1 and grid[y * N + x + 2] == v then return true end
      if y < N - 1 and grid[(y + 1) * N + x + 1] == v then return true end
    end
  end
  return false
end

local function new_game()
  grid = {}
  for i = 1, N * N do grid[i] = 0 end
  score, won, over, keep_going = 0, false, false, false
  add_tile()
  add_tile()
end

local function save()
  local t = {score}
  for i = 1, N * N do t[#t + 1] = grid[i] end
  fs.write("game.txt", table.concat(t, " "))
  fs.write("best.txt", tostring(best))
end

local function load_game()
  best = tonumber(fs.read("best.txt") or "") or 0
  local s = fs.read("game.txt")
  if s then
    local v = {}
    for n in s:gmatch("%d+") do v[#v + 1] = tonumber(n) end
    if #v == N * N + 1 then
      score = v[1]
      grid = {}
      for i = 1, N * N do grid[i] = v[i + 1] end
      won, over, keep_going = false, not can_move(), true
      return
    end
  end
  new_game()
end

-- slides one line (4 cells, read in the direction of the move); returns the new line
local function slide(line)
  local out, i = {}, 1
  local vals = {}
  for _, v in ipairs(line) do if v ~= 0 then vals[#vals + 1] = v end end
  while i <= #vals do
    if vals[i] == vals[i + 1] then
      local v = vals[i] * 2
      out[#out + 1] = v
      score = score + v
      if v == 2048 and not keep_going then won = true end
      i = i + 2
    else
      out[#out + 1] = vals[i]
      i = i + 1
    end
  end
  while #out < N do out[#out + 1] = 0 end
  return out
end

local function move(dx, dy)
  local moved = false
  for a = 0, N - 1 do
    -- the cells of one row or column, from the side the tiles go to
    local idx = {}
    for b = 0, N - 1 do
      local x, y
      if dx ~= 0 then
        y = a; x = dx > 0 and N - 1 - b or b
      else
        x = a; y = dy > 0 and N - 1 - b or b
      end
      idx[#idx + 1] = y * N + x + 1
    end
    local line = {}
    for k, i in ipairs(idx) do line[k] = grid[i] end
    local out = slide(line)
    for k, i in ipairs(idx) do
      if grid[i] ~= out[k] then moved = true end
      grid[i] = out[k]
    end
  end
  if moved then
    add_tile()
    if score > best then best = score end
    over = not can_move()
  end
end

function init() load_game() end
function quit() save() end

function key(k, nav)
  if k == "n" or k == "N" then new_game(); return true end
  if won then
    if nav == "ok" then won = false; keep_going = true end
    return nav ~= "back"
  end
  if over then
    if nav == "ok" then new_game() end
    return nav ~= "back"
  end
  if nav == "up" then move(0, -1)
  elseif nav == "down" then move(0, 1)
  elseif nav == "left" then move(-1, 0)
  elseif nav == "right" then move(1, 0)
  else return false end
  return true
end

local function tile(x, y, v)
  gfx.rrect(x, y, T, T, 5, v == 0 and gfx.PANEL or (COLORS[v] or gfx.rgb(170, 110, 240)))
  if v == 0 then return end
  local s = tostring(v)
  local f = #s <= 2 and "l" or (#s == 3 and "b" or "s")
  local h = gfx.fonth(f)
  gfx.text(x + T // 2, y + (T - h) // 2, s, v <= 4 and gfx.TEXT or gfx.BG, f, "center")
end

function draw()
  gfx.clear(gfx.BG)
  local size = N * T + (N + 1) * G
  gfx.rrect(BX, BY, size, size, 7, gfx.rgb(20, 22, 30))
  for y = 0, N - 1 do
    for x = 0, N - 1 do
      tile(BX + G + x * (T + G), BY + G + y * (T + G), grid[y * N + x + 1])
    end
  end
  local rx = BX + size + 14
  gfx.text(rx, 4, txt("PUNTI", "SCORE"), gfx.DIM, "s")
  gfx.text(rx, 16, tostring(score), gfx.TEXT, "l")
  gfx.text(rx, 40, txt("RECORD", "BEST"), gfx.DIM, "s")
  gfx.text(rx, 52, tostring(best), gfx.ACC, "l")
  gfx.box(rx, 80, gfx.W - rx - 6, txt("; . , / sposta · n nuova partita", "; . , / move · n new game"), gfx.DIM, "s", 3)
  if won or over then
    gfx.rrect(BX + 10, 36, size - 20, 44, 8, gfx.PANEL)
    gfx.text(BX + size // 2, 41, won and txt("2048!", "2048!") or txt("Fine", "Game over"), won and gfx.OK or gfx.ACC, "l", "center")
    gfx.text(BX + size // 2, 62, won and txt("ok continua", "ok goes on") or txt("ok di nuovo", "ok again"), gfx.DIM, "s", "center")
  end
end
