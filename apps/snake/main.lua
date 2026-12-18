-- Snake for TesseraOS: ; . , / (or fn + arrows, or w a s d) turn, ok pauses, ` leaves.
local IT = sys.lang() == "it"
local CELL, COLS, ROWS = 6, 40, 19
local OX, OY = 0, 1

local snake, dir, turns, food, score, best, state, wait, step

local function txt(it, en) return IT and it or en end

local function load_best()
  local s = fs.read("best.txt")
  best = tonumber(s or "") or 0
end

local function place_food()
  local free = {}
  local used = {}
  for _, p in ipairs(snake) do used[p.y * COLS + p.x] = true end
  for y = 0, ROWS - 1 do
    for x = 0, COLS - 1 do
      if not used[y * COLS + x] then free[#free + 1] = {x = x, y = y} end
    end
  end
  food = free[math.random(#free)]
end

local function reset()
  snake = {{x = 12, y = 9}, {x = 11, y = 9}, {x = 10, y = 9}}
  dir = {x = 1, y = 0}
  turns = {}
  score = 0
  step = 140
  wait = 0
  state = "ready"
  place_food()
  app.title(app.name)
end

function init()
  load_best()
  reset()
  app.fps(30)
end

local DIRS = {
  up = {x = 0, y = -1}, down = {x = 0, y = 1}, left = {x = -1, y = 0}, right = {x = 1, y = 0},
  w = {x = 0, y = -1}, s = {x = 0, y = 1}, a = {x = -1, y = 0}, d = {x = 1, y = 0},
}

function key(k, nav)
  local d = DIRS[nav or ""] or DIRS[k]
  if d then
    if state == "ready" then state = "run" end
    if state ~= "run" then return true end
    -- at most two turns waiting, never straight back
    local last = turns[#turns] or dir
    if #turns < 2 and not (d.x == -last.x and d.y == -last.y) and not (d.x == last.x and d.y == last.y) then
      turns[#turns + 1] = d
    end
    return true
  end
  if nav == "ok" or k == "enter" then
    if state == "run" then state = "pause"
    elseif state == "over" then reset()
    else state = "run" end
    return true
  end
  return false
end

local function move()
  if #turns > 0 then dir = table.remove(turns, 1) end
  local h = snake[1]
  local nx, ny = h.x + dir.x, h.y + dir.y
  if nx < 0 or ny < 0 or nx >= COLS or ny >= ROWS then state = "over" end
  for i = 1, #snake - 1 do
    if snake[i].x == nx and snake[i].y == ny then state = "over" end
  end
  if state == "over" then
    if score > best then best = score; fs.write("best.txt", tostring(best)) end
    return
  end
  table.insert(snake, 1, {x = nx, y = ny})
  if nx == food.x and ny == food.y then
    score = score + 1
    step = math.max(60, step - 4)
    app.title(app.name .. "  " .. score)
    place_food()
  else
    table.remove(snake)
  end
end

function update(dt)
  if state ~= "run" then return end
  wait = wait + dt
  while wait >= step and state == "run" do
    wait = wait - step
    move()
  end
end

local function panel(title, line1, line2)
  local w = 170
  local x = (gfx.W - w) // 2
  gfx.rrect(x, 22, w, 70, 10, gfx.PANEL)
  gfx.rframe(x, 22, w, 70, 10, gfx.LINE)
  gfx.text(gfx.W // 2, 30, title, gfx.ACC, "l", "center")
  gfx.text(gfx.W // 2, 54, line1, gfx.TEXT, "m", "center")
  gfx.text(gfx.W // 2, 72, line2, gfx.DIM, "s", "center")
end

function draw()
  gfx.clear(gfx.BG)
  gfx.rframe(OX, OY - 1, COLS * CELL, ROWS * CELL + 2, 2, gfx.LINE)
  gfx.circle(OX + food.x * CELL + 3, OY + food.y * CELL + 3, 3, gfx.ACC)
  local n = #snake
  for i = n, 1, -1 do
    local p = snake[i]
    local c = i == 1 and gfx.OK or gfx.mix(gfx.OK, gfx.ACC2, (i * 160) // n)
    gfx.rrect(OX + p.x * CELL, OY + p.y * CELL, CELL - 1, CELL - 1, 1, c)
  end
  if state == "ready" then
    panel(app.name, txt("Record: ", "Best: ") .. best, txt("; . , / per partire", "; . , / to start"))
  elseif state == "pause" then
    panel(txt("Pausa", "Paused"), txt("Punti: ", "Score: ") .. score, txt("ok riprende", "ok resumes"))
  elseif state == "over" then
    panel(txt("Fine", "Game over"), txt("Punti: ", "Score: ") .. score .. "   " .. txt("Record: ", "Best: ") .. best,
      txt("ok gioca ancora · ` esci", "ok play again · ` leave"))
  end
end
