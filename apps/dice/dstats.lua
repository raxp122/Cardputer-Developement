-- dstats.lua - what the statistics of the dice say (only the statistics screen loads it).
-- st is the table of dice.lua: st[sides][face] = how many times the face came up.
local D = require("dice")
local M = {}

-- n, sum, expected sum, variance of the sum; sides 0 = all dice
local function sums(st, sides)
  local n, sum, mu, var = 0, 0, 0, 0
  for _, k in ipairs(D.TYPES) do
    if sides == 0 or sides == k then
      local c = 0
      for v = 1, k do c = c + st[k][v]; sum = sum + st[k][v] * v end
      n = n + c
      mu = mu + c * (k + 1) / 2
      var = var + c * (k * k - 1) / 12
    end
  end
  return n, sum, mu, var
end

function M.count(st, sides) return (sums(st, sides or 0)) end

function M.mean(st, sides)
  local n, sum = sums(st, sides or 0)
  return n > 0 and sum / n or 0
end

-- the normal distribution up to z (Abramowitz and Stegun 7.1.26, error < 2e-7)
function M.normal_cdf(z)
  local x = math.abs(z) / math.sqrt(2)
  local t = 1 / (1 + 0.3275911 * x)
  local y = 1 - (((((1.061405429 * t - 1.453152027) * t) + 1.421413741) * t - 0.284496736) * t + 0.254829592) * t * math.exp(-x * x)
  return z >= 0 and 0.5 * (1 + y) or 0.5 * (1 - y)
end

-- 0..100: 50 is exactly average, 84 one standard deviation above, 16 one below
function M.luck(st)
  local n, sum, mu, var = sums(st, 0)
  if var <= 0 then return 50 end
  local l = math.floor(M.normal_cdf((sum - mu) / math.sqrt(var)) * 100 + 0.5)
  return math.max(0, math.min(100, l))
end

-- chi-square test of the faces: the probability that a fair die gives faces this uneven;
-- -1 when there are too few rolls to tell (fewer than 5 per face)
function M.fair_p(st, sides)
  local f = st[sides]
  if not f then return -1 end
  local n = 0
  for v = 1, sides do n = n + f[v] end
  local e = n / sides
  if e < 5 then return -1 end
  local chi = 0
  for v = 1, sides do chi = chi + (f[v] - e) ^ 2 / e end
  -- Wilson-Hilferty: (chi / k)^(1/3) is close to normal
  local k = sides - 1
  local m, sd = 1 - 2 / (9 * k), math.sqrt(2 / (9 * k))
  local z = ((chi / k) ^ (1 / 3) - m) / sd
  return 1 - M.normal_cdf(z)
end

return M
