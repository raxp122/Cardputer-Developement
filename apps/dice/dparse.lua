-- dparse.lua - a roll from what the player types (only the typing screen loads it).
local D = require("dice")
local P = {}

-- what a player types: "d20", "2d6+3", "4d6kh3", "4d6dl1", "d%", "3D8 - 1", "dh", "dh+2",
-- optionally followed by "adv" / "dis" (also "van" / "sva"). nil when it is not a roll.
function P.parse(text)
  local t = string.lower(text or ""):gsub("%s+", "")
  local mode = D.NORMAL
  -- the longer words first: "svantaggio" also ends with "vantaggio"
  local suffix = {{"svantaggio", D.DIS}, {"vantaggio", D.ADV}, {"adv", D.ADV}, {"dis", D.DIS},
                  {"van", D.ADV}, {"sva", D.DIS}}
  for _, w in ipairs(suffix) do
    local word = w[1]
    if #t > #word and t:sub(-#word) == word then mode = w[2]; t = t:sub(1, -#word - 1); break end
  end
  local dh, dhrest = t:match("^(dh)(.*)$")
  if dh then
    local d6, rest = dhrest:match("^([+-]d6)(.*)$")
    if d6 then mode = d6:sub(1, 1) == "+" and D.DH_ADV or D.DH_DIS
    else mode = mode == D.ADV and D.DH_ADV or mode == D.DIS and D.DH_DIS or D.DH; rest = dhrest end
    if rest == "" then return D.spec(2, 12, 0, mode, 0) end
    local m = rest:match("^([+-]%d+)$")
    if not m then return nil end
    return D.spec(2, 12, tonumber(m), mode, 0)
  end
  local count, sides, rest = t:match("^(%d*)d(%d+)(.*)$")
  if not count then count, rest = t:match("^(%d*)d%%(.*)$"); sides = count and "100" end
  if not count then return nil end
  count = count == "" and 1 or tonumber(count)
  sides = tonumber(sides)
  if count < 1 or count > D.MAX or sides < 2 or sides > 100 then return nil end
  local drop = 0
  local kind, k, rest2 = rest:match("^([kd][hl])(%d+)(.*)$")
  if kind then
    k = tonumber(k)
    if kind == "kh" then drop = count - k elseif kind == "dl" then drop = k else return nil end
    if drop < 0 or drop >= count then return nil end
    rest = rest2
  end
  local mod = 0
  if rest ~= "" then
    local m = rest:match("^([+-]%d+)$")
    if not m then return nil end
    mod = tonumber(m)
    if mod < -99 or mod > 99 then return nil end
  end
  return D.spec(count, sides, mod, mode, drop)
end

return P
