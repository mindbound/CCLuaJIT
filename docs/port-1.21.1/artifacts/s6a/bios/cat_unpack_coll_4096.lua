-- cat_unpack_coll_4096 (S6a Tier 0 13s): 197 calls of __concat = unpack in one instruction, over a table whose hash part holds one chain of 4,096 number keys.
local function collide_keys(N, T)
  local P32, floor, ldexp = 2^32, math.floor, math.ldexp
  local XT = {}
  for a = 0, 255 do
    for b = 0, 255 do
      local r, x, y, bit = 0, a, b, 1
      for k = 1, 8 do
        local xa, xb = x % 2, y % 2
        if xa ~= xb then r = r + bit end
        x = (x - xa) / 2; y = (y - xb) / 2; bit = bit * 2
      end
      XT[a * 256 + b] = r
    end
  end
  local function bxor(a, b)
    local r, m = 0, 1
    for k = 1, 4 do
      local x, y = a % 256, b % 256
      r = r + XT[x * 256 + y] * m
      a = (a - x) / 256; b = (b - y) / 256; m = m * 256
    end
    return r
  end
  local function rol(x, n) return (x * 2^n) % P32 + floor(x / 2^(32 - n)) end
  local keys, n, k = {}, 0, 0
  while n < N do
    k = k + 1
    local lo2 = (k * 2654435761) % P32
    local hi3 = (T + rol(lo2, 13)) % P32
    local H = rol(bxor(hi3, lo2), 13)
    if H % 2 == 0 then
      local lo = bxor((lo2 + rol(H, 14)) % P32, H)
      local hi = H / 2
      local e = floor(hi / 2^20)
      if e ~= 2047 and e ~= 0 then
        local v = ldexp(2^52 + (hi % 2^20) * P32 + lo, e - 1075)
        if v ~= floor(v) then n = n + 1; keys[n] = v end
      end
    end
  end
  return keys
end

local o = {}
local NH = 4096 - 32
local keys = collide_keys(NH, 0x2468ACE1)
for j = 1, NH do o[keys[j]] = true end
keys = nil
local k = 1 while k <= 8192 do o[k] = true k = k * 2 end
o[203] = 203
assert(#o == 8192, 'unexpected #o ' .. #o)
setmetatable(o, {__concat = unpack})
local i = 203
t.gate()
::top::
local x = o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. i
goto top
