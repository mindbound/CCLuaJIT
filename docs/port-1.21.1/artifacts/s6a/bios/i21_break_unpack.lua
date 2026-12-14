-- i21_break_unpack (S6a Tier 0 13s): string.format of unpack(tt, 1, 7990) over 65,536 number keys that share one hash chain.
-- Lines 3-50 are lines 2-49 of soft_unpack.lua; the last six lines are the case's lines in S6a.md section 6.1.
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

local N = 65536
local keys = collide_keys(N, 0x2468ACE1)
local tt = {}
for i = 1, N do tt[keys[i]] = true end
keys = nil
local fmt = string.rep('%s,', 7990)
local ok = pcall(function() t.req(1) while true do end end)
t.gate()
local s = string.format(fmt, unpack(tt, 1, 7990))
t.report(ok and 2 or 1)
error("done", 0)
