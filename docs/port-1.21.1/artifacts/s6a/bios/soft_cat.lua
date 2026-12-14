-- soft_cat (S6a Tier 0 13s): one concatenation of 194 operands inside a function in a pcall argument (196 do not parse there), __concat = table.maxn over 4,194,304 slots.
local o = setmetatable({}, {__concat = table.maxn})
for i = 1, 4194304 do o[i] = true end
for i = 2, 4194304 do o[i] = nil end
t.gate()
local ok, e = pcall(function() return o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o end)
t.report(1)
error('after pcall: ' .. tostring(ok) .. '|' .. tostring(e):sub(1, 60), 0)
