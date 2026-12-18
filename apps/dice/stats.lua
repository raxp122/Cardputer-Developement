-- stats.lua - how the faces of each die came up, and whether they look fair (loaded by main.lua).
local ctx = ...
local D, st, IT = ctx.D, ctx.st, ctx.IT
-- the maths, freed with this screen
local DS = load(fs.read("dstats.lua") or "", "@dstats.lua")()

local S = {
  stats = {"Statistiche", "Statistics"},
  luck = {"Fortuna", "Luck"},
  dice_n = {" dadi", " dice"},
  mean = {"media %.2f, attesa %.1f", "mean %.2f, expected %.1f"},
  fair = {"Le facce escono in modo equo", "The faces come up fairly"},
  unfair = {"Facce sbilanciate: strano per un dado equo", "Uneven faces: unlikely for a fair die"},
  few = {"Pochi tiri per giudicare (5 per faccia)", "Too few rolls to tell (5 per face)"},
  stats_hint = {", / dado · fn+del azzera · ` indietro", ", / die · fn+del resets · ` back"},
  again = {"Premi di nuovo fn+del per cancellare", "Press fn+del again to clear"},
}
local function t(k) return S[k][IT and 1 or 2] end

-- the die of the roll, or the one rolled most when that one never was
local type_i = ctx.type_index()
if DS.count(st.stats, D.TYPES[type_i]) == 0 then
  local most = 0
  for i, k in ipairs(D.TYPES) do
    local n = DS.count(st.stats, k)
    if n > most then most, type_i = n, i end
  end
end
local confirm = false
local M = {}

function M.draw()
  gfx.clear()
  local stats = st.stats
  local k = D.TYPES[type_i]
  gfx.text(6, 0, t("stats"), gfx.ACC, "b")
  gfx.text(gfx.W - 6, 2, t("luck") .. " " .. DS.luck(stats) .. "/100 · " .. DS.count(stats, 0) .. t("dice_n"),
    gfx.DIM, "s", "right")
  -- the faces as bars (the d100 in groups of ten)
  local f = stats[k]
  local bins = {}
  if k == 100 then
    for b = 1, 10 do
      local s = 0
      for v = (b - 1) * 10 + 1, b * 10 do s = s + f[v] end
      bins[b] = s
    end
  else
    for v = 1, k do bins[v] = f[v] end
  end
  local n = #bins
  local maxv = 1
  for _, v in ipairs(bins) do if v > maxv then maxv = v end end
  local bw = math.min(22, (gfx.W - 20) // n)
  local x0 = (gfx.W - bw * n) // 2
  local base = 62
  for i, v in ipairs(bins) do
    local h = v * 44 // maxv
    local x = x0 + (i - 1) * bw
    gfx.rect(x + 1, base - h, bw - 2, h, i % 2 == 0 and gfx.ACC or gfx.mix(gfx.ACC, gfx.WARN, 120))
    if n <= 12 or i == 1 or i == n or i % 5 == 0 then
      gfx.text(x + bw // 2, base + 2, k == 100 and tostring(i * 10) or tostring(i), gfx.DIM, "s", "center")
    end
  end
  local count = DS.count(stats, k)
  local x = gfx.text(6, 76, "d" .. k .. " · " .. count, gfx.TEXT, "b")
  if count > 0 then gfx.text(x + 8, 78, string.format(t("mean"), DS.mean(stats, k), (k + 1) / 2), gfx.DIM, "s") end
  local p = DS.fair_p(stats, k)
  gfx.text(6, 91, p < 0 and t("few") or p < 0.01 and t("unfair") or t("fair"),
    p < 0 and gfx.DIM or p < 0.01 and gfx.WARN or gfx.OK, "s")
  gfx.text(gfx.W // 2, 104, confirm and t("again") or t("stats_hint"), confirm and gfx.WARN or gfx.DIM, "s", "center")
end

function M.key(k, nav)
  if nav == "back" then ctx.close(); return true end
  if nav == "left" then type_i = (type_i - 2) % #D.TYPES + 1 end
  if nav == "right" then type_i = type_i % #D.TYPES + 1 end
  if k == "delete" then
    if confirm then st.stats = D.stats_new(); ctx.save_history(); confirm = false
    else confirm = true end
  elseif nav then
    confirm = false
  end
  return true
end

return M
