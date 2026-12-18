-- typing.lua - typing a roll: "3d6+2", "d20 adv", "4d6kh3", "dh+1" (loaded by main.lua).
-- Run with (ctx, first): first is the key that opened it.
local ctx, typed = ...
local D, IT = ctx.D, ctx.IT
-- the parser, freed with this screen
local P = load(fs.read("dparse.lua") or "", "@dparse.lua")()

local S = {
  typing = {"Scrivi un tiro", "Type a roll"},
  typing_hint = {"es. 3d6+2, d20 adv, 4d6kh3, dh+1", "e.g. 3d6+2, d20 adv, 4d6kh3, dh+1"},
  not_roll = {"Non è un tiro: ", "Not a roll: "},
}
local function t(k) return S[k][IT and 1 or 2] end

local CHARS = "0123456789dD+-%khlKHLadvisnotgADVISNOTG "
local M = {fps = 4}   -- the cursor blinks

function M.draw()
  ctx.draw_main()
  gfx.rrect(4, 10, gfx.W - 8, 70, 10, gfx.PANEL)
  gfx.rframe(4, 10, gfx.W - 8, 70, 10, gfx.ACC)
  gfx.text(16, 16, t("typing"), gfx.ACC, "b")
  local s = typed
  while #s > 1 and gfx.textw(s, "l") > gfx.W - 40 do s = s:sub(2) end
  local x = gfx.text(16, 36, s, gfx.TEXT, "l")
  if (sys.millis() // 500) % 2 == 0 then gfx.rect(x + 1, 36, 2, gfx.fonth("l"), gfx.ACC) end
  local p = P.parse(typed)
  gfx.text(16, 60, p and ("= " .. D.format(p) .. " " .. ctx.mode_tag(p)) or t("typing_hint"),
    p and gfx.ACC2 or gfx.DIM, "s")
end

function M.key(k, nav)
  if k == "enter" then
    local p = P.parse(typed)
    if p then ctx.roll(p) else app.toast(t("not_roll") .. typed) end
  elseif k == "`" or k == "esc" or (k == "backspace" and typed == "") then
    ctx.close()
  elseif k == "backspace" then
    typed = typed:sub(1, -2)
  elseif #k == 1 and #typed < 24 and CHARS:find(k, 1, true) then
    typed = typed .. k
  end
  return true
end

return M
