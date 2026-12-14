-- soft_cat_top (S6a Tier 0 13s): a concatenation of 198 operands (197 __concat calls) at the top level of the bios, __concat = table.maxn over 4,194,304 slots.
local o = setmetatable({}, {__concat = table.maxn})
for i = 1, 4194304 do o[i] = true end
for i = 2, 4194304 do o[i] = nil end
t.gate()
local x = o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o .. o
t.report(1)
while true do end
