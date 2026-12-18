-- help.lua - the keys (loaded by main.lua).
local ctx = ...
local IT = ctx.IT

-- key, Italian, English; two columns
local HELP = {
  {"ok", "lancia", "roll"},
  {", /", "tipo di dado", "die type"},
  {"; .", "quanti dadi", "how many"},
  {"+ -", "modificatore", "modifier"},
  {"m", "vantaggio, DH", "advantage, DH"},
  {"0-9 d", "scrivi: 3d6+2", "type: 3d6+2"},
  {"s", "salva il tiro", "save the roll"},
  {"l", "tiri salvati", "saved rolls"},
  {"h", "cronologia", "history"},
  {"c", "caratteristiche", "ability scores"},
  {"i", "statistiche", "statistics"},
  {"fn+del", "di nuovo d20", "back to d20"},
}

local M = {}

function M.draw()
  gfx.clear()
  gfx.text(6, 0, IT and "Tasti" or "Keys", gfx.ACC, "b")
  gfx.text(gfx.W - 6, 2, IT and "Daggerheart: ; . modificatore" or "Daggerheart: ; . modifier", gfx.DIM, "s", "right")
  for i, h in ipairs(HELP) do
    local x, y = i <= 6 and 2 or 118, 20 + ((i - 1) % 6) * 16
    gfx.rrect(x, y, 38, 14, 4, gfx.PANEL)
    gfx.text(x + 19, y + 1, h[1], gfx.ACC, "s", "center")
    gfx.text(x + 42, y + 1, IT and h[2] or h[3], gfx.TEXT, "s")
  end
end

function M.key() ctx.close(); return true end

return M
