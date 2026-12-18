-- name.lua - saving the roll under a name (loaded by main.lua). The list is saved.txt.
local ctx = ...
local D, st, IT = ctx.D, ctx.st, ctx.IT

local S = {
  name = {"Nome del tiro", "Roll name"},
  name_hint = {"ok salva · vuoto: ", "ok saves · empty: "},
  saved = {"Tiro salvato", "Roll saved"},
  already = {"Già salvato", "Already saved"},
  full = {"Elenco pieno: eliminane uno", "The list is full: delete one"},
}
local function t(k) return S[k][IT and 1 or 2] end

local typed = ""
local M = {fps = 4}   -- the cursor blinks

function M.draw()
  ctx.draw_main()
  gfx.rrect(4, 10, gfx.W - 8, 70, 10, gfx.PANEL)
  gfx.rframe(4, 10, gfx.W - 8, 70, 10, gfx.ACC)
  gfx.text(16, 16, t("name"), gfx.ACC, "b")
  local s = typed
  while #s > 1 and gfx.textw(s, "l") > gfx.W - 40 do s = s:sub(2) end
  local x = gfx.text(16, 36, s, gfx.TEXT, "l")
  if (sys.millis() // 500) % 2 == 0 then gfx.rect(x + 1, 36, 2, gfx.fonth("l"), gfx.ACC) end
  gfx.text(16, 60, t("name_hint") .. D.format(st.spec), gfx.DIM, "s")
end

local function save()
  local spec = D.clamp(st.spec)
  local name = typed:gsub("[%c|]", " "):gsub("^%s+", ""):gsub("%s+$", "")
  local text = fs.read("saved.txt") or ""
  local n = 0
  for line in text:gmatch("[^\n]+") do
    n = n + 1
    local nm, sp = line:match("^([^|]*)|(.*)$")
    sp = D.decode(sp or "")
    if sp and D.same(sp, spec) and (name == "" or name == nm) then app.toast(t("already")); return end
  end
  if n >= ctx.SAVED_MAX then app.toast(t("full")); return end
  if name == "" then name = D.format(spec) end
  fs.write("saved.txt", text .. (text:match("[^\n]$") and "\n" or "") .. name .. "|" .. D.encode(spec))
  app.toast(t("saved"))
end

function M.key(k, nav)
  if k == "enter" then save(); ctx.close()
  elseif k == "esc" or k == "`" or (k == "backspace" and typed == "") then ctx.close()
  elseif k == "backspace" then typed = typed:sub(1, -2)
  elseif #k == 1 and #typed < 20 then typed = typed .. k end
  return true
end

return M
