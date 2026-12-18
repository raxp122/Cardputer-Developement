-- abil.lua - ability scores: six times 4d6, the lowest dropped (loaded by main.lua).
local ctx = ...
local D, IT = ctx.D, ctx.IT

local S = {
  abil = {"Caratteristiche", "Ability scores"},
  abil_sub = {"4d6, scarta il più basso", "4d6, drop the lowest"},
  abil_hint = {"ok tira di nuovo · ` indietro", "ok rolls again · ` back"},
  total = {"Totale ", "Total "},
}
local function t(k) return S[k][IT and 1 or 2] end

local abil = D.abilities()
local M = {}

function M.draw()
  gfx.clear()
  gfx.text(6, 0, t("abil"), gfx.ACC, "b")
  gfx.text(gfx.W - 6, 2, t("abil_sub"), gfx.DIM, "s", "right")
  local sum = 0
  for i, a in ipairs(abil) do
    sum = sum + a.score
    local x, y = 4 + ((i - 1) % 3) * 78, 18 + ((i - 1) // 3) * 40
    gfx.rrect(x, y, 74, 37, 7, gfx.PANEL)
    local c = a.score >= 15 and gfx.OK or a.score <= 7 and gfx.ERR or gfx.TEXT
    gfx.text(x + 8, y + 3, tostring(a.score), c, "l")
    gfx.text(x + 66, y + 6, string.format("%+d", D.ability_mod(a.score)), gfx.ACC2, "b", "right")
    gfx.text(x + 8, y + 23, D.breakdown(a.roll), gfx.DIM, "s")
  end
  gfx.text(6, 101, t("total") .. sum, gfx.TEXT, "s")
  gfx.text(gfx.W - 6, 101, t("abil_hint"), gfx.DIM, "s", "right")
end

function M.key(k, nav)
  if nav == "back" then ctx.close()
  elseif nav == "ok" or k == "enter" then abil = D.abilities() end
  return true
end

return M
