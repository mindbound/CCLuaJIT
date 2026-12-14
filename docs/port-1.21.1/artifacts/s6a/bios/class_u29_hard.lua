-- class_u29_hard (S6a Tier 0 13s): max_expand over a bracket set of 14,500,000 '%u' items (29 MB, plus 'a'). Each subject char
-- runs matchbracketclass over the whole set (match_class per item, the slowest set encoding measured). Without the
-- poll per char of a set, patch 07 polls max_expand only when the subject address crosses a 4,096-byte boundary.
-- The pattern is built with table.concat of 1 MB pieces, so it fits under the cap beside G->tmpbuf.
-- Phase 1 (a cheap 1 MB 'b' set): a SOFT 50 ms after the first gate is raised at a poll, and its time gives the index j
-- of a poll boundary. Phase 2: the 29 MB set from j+151, so that the next 4,096-byte boundary is about 3,900 chars
-- away; HARD or CLOSE 100 ms after the second gate. Uses t.now() (milliseconds).
local N = 8800
local src = string.rep('a', N)
local pat1 = '[' .. string.rep('b', 1e6) .. 'a]*$'
local piece = string.rep('%u', 500000)
local P = {'['} for i = 1, 29 do P[#P + 1] = piece end P[#P + 1] = 'a]*$'
local pat2 = table.concat(P)
P = nil piece = nil
local now = t.now
local cal = string.sub(src, 1, 1000)
local c0 = now()
string.find(cal, pat1)
local c = (now() - c0) / 1002
t.gate()
local t0 = now()
local ok, e = pcall(string.find, src, pat1)
local dt = now() - t0
local j = math.floor(dt / c + 0.5)
t.report(j)
t.gate()
while true do local a, b = string.find(src, pat2, j + 151) end
