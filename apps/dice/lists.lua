-- lists.lua - the saved rolls and the history (loaded by main.lua).
-- Run with (ctx, kind): kind is "saved" or "history". The saved rolls live in saved.txt
-- ("name|spec" lines; name.lua adds them) and in memory only while this screen is open.
local ctx, kind = ...
local D, st, IT = ctx.D, ctx.st, ctx.IT

local S = {
  favs = {"Tiri salvati", "Saved rolls"},
  no_favs = {"Nessun tiro salvato. Prepara un tiro e premi s.", "No saved rolls. Set up a roll and press s."},
  favs_hint = {"ok lancia · fn+del elimina · ` indietro", "ok rolls · fn+del deletes · ` back"},
  history = {"Cronologia", "History"},
  no_history = {"Nessun tiro", "No rolls yet"},
  hist_hint = {"ok rilancia · fn+del svuota · ` indietro", "ok rolls again · fn+del clears · ` back"},
  again = {"Premi di nuovo fn+del per cancellare", "Press fn+del again to clear"},
}
local function t(k) return S[k][IT and 1 or 2] end

local saved = {}
if kind == "saved" then
  for line in (fs.read("saved.txt") or ""):gmatch("[^\n]+") do
    local name, sp = line:match("^([^|]*)|(.*)$")
    sp = D.decode(sp or "")
    if sp and #saved < ctx.SAVED_MAX then saved[#saved + 1] = {name = name, spec = sp} end
  end
end

local function save_saved()
  local out = {}
  for i, e in ipairs(saved) do out[i] = e.name:gsub("[%c|]", " ") .. "|" .. D.encode(e.spec) end
  fs.write("saved.txt", table.concat(out, "\n"))
end

-- a line of the history: spec, result, time (nil when the line is damaged)
local function history_entry(i)
  local sp, res, tm = (st.history[i] or ""):match("^([^|]*)|([^|]*)|([^|]*)$")
  sp, res = D.decode(sp or ""), D.decode_result(res or "")
  if sp and res then return sp, res, tm end
end

local ROW, VISIBLE = 22, 4
local sel, top = 1, 1
local confirm = false

local function move(n, nav)
  if nav == "up" and sel > 1 then sel = sel - 1 end
  if nav == "down" and sel < n then sel = sel + 1 end
  if sel > n then sel = math.max(1, n) end
  if sel < top then top = sel end
  if sel >= top + VISIBLE then top = sel - VISIBLE + 1 end
end

local function draw_list(title, n, row, empty, hint)
  gfx.clear()
  gfx.text(6, 0, title, gfx.ACC, "b")
  if n == 0 then gfx.box(6, 26, gfx.W - 12, empty, gfx.DIM, "m", 4) end
  for i = top, math.min(n, top + VISIBLE - 1) do
    local y = 17 + (i - top) * ROW
    if i == sel then gfx.rrect(2, y, gfx.W - 4, ROW - 1, 6, gfx.mix(gfx.BG, gfx.ACC, 60)) end
    row(i, y)
  end
  if n > VISIBLE then
    local h = math.max(8, VISIBLE * ROW * VISIBLE // n)
    gfx.rrect(gfx.W - 3, 17 + (VISIBLE * ROW - h) * (top - 1) // math.max(1, n - VISIBLE), 2, h, 1, gfx.LINE)
  end
  gfx.text(gfx.W // 2, 104, confirm and t("again") or hint, confirm and gfx.WARN or gfx.DIM, "s", "center")
end

local function saved_row(i, y)
  local e = saved[i]
  local f = D.format(e.spec) .. " " .. ctx.mode_tag(e.spec)
  local fw = gfx.textw(f, "s")
  gfx.text(gfx.W - 8, y + 5, f, gfx.DIM, "s", "right")
  local name = e.name
  while #name > 1 and gfx.textw(name, "b") > gfx.W - 24 - fw do name = name:sub(1, -2) end
  gfx.text(8, y + 3, name, gfx.TEXT, "b")
end

local function history_row(i, y)
  local sp, res, tm = history_entry(i)
  if not sp then return end
  local x = 8
  if tm ~= "" then x = gfx.text(8, y + 5, tm, gfx.DIM, "s") + 6 end
  x = gfx.text(x, y + 3, D.format(sp), gfx.TEXT, "b") + 6
  local total = tostring(res.total)
  local tw = gfx.textw(total, "b")
  local b = D.breakdown(res)
  while #b > 1 and gfx.textw(b, "s") > gfx.W - 20 - tw - x do b = b:sub(1, -2) end
  gfx.text(x, y + 5, b, gfx.DIM, "s")
  gfx.text(gfx.W - 8, y + 3, total, ctx.result_color(res), "b", "right")
end

local M = {}

function M.draw()
  if kind == "history" then
    draw_list(t("history"), #st.history, history_row, t("no_history"), t("hist_hint"))
  else
    draw_list(t("favs"), #saved, saved_row, t("no_favs"), t("favs_hint"))
  end
end

function M.key(k, nav)
  if nav == "back" then ctx.close(); return true end
  local list = kind == "history" and st.history or saved
  move(#list, nav)
  if (nav == "ok" or k == "enter") and list[sel] then
    local sp = kind == "history" and history_entry(sel) or saved[sel].spec
    if sp then ctx.roll(sp) end
    return true
  end
  if k == "delete" then
    if kind == "saved" then
      if list[sel] then
        table.remove(list, sel)
        save_saved()
        move(#list, nil)
      end
    elseif confirm then
      for i = #list, 1, -1 do list[i] = nil end
      ctx.save_history()
      confirm = false
      move(0, nil)
    else
      confirm = true
    end
  elseif nav then
    confirm = false
  end
  return true
end

return M
