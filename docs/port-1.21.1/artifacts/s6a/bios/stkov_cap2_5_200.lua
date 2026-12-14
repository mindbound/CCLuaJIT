local reached, lmode, rmode, lim = false, 0, 0, 1000
local S, P = string.rep('a', 10000), '.-.-.-.-b$'
local PAD = {} for i = 1, 300 do PAD[i] = i end
local function leaf(...)
  reached = true
  if lmode == 1 then while true do end end
  if lmode == 2 then for i = 1, 30000 do local f = function() end end end
  if lmode == 3 then string.find(S, P) end
  if lmode == 5 then local i = 0 while i ~= lim do i = i + 1 end end
end
local function rec(n, k)
  local a1, a2, a3, a4, a5, a6, a7, a8, a9, a10, a11, a12, a13, a14, a15, a16, a17, a18, a19, a20, a21, a22, a23, a24, a25, a26, a27, a28, a29, a30, a31, a32, a33, a34, a35, a36, a37, a38, a39, a40, a41, a42, a43, a44, a45, a46, a47, a48, a49, a50, a51, a52, a53, a54, a55, a56, a57, a58, a59, a60, a61, a62, a63, a64, a65, a66, a67, a68, a69, a70, a71, a72, a73, a74, a75, a76, a77, a78, a79, a80, a81, a82, a83, a84, a85, a86, a87, a88, a89, a90, a91, a92, a93, a94, a95, a96, a97, a98, a99, a100, a101, a102, a103, a104, a105, a106, a107, a108, a109, a110, a111, a112, a113, a114, a115, a116, a117, a118, a119, a120, a121, a122, a123, a124, a125, a126, a127, a128, a129, a130, a131, a132, a133, a134, a135, a136, a137, a138, a139, a140, a141, a142, a143, a144, a145, a146, a147, a148, a149, a150, a151, a152, a153, a154, a155, a156, a157, a158, a159, a160, a161, a162, a163, a164, a165, a166, a167, a168, a169, a170, a171, a172, a173, a174, a175, a176, a177, a178, a179, a180
  if rmode == 6 then local f = function() end end
  if n == 0 then
    if rmode == 4 then pcall(unpack, PAD, 1, 300) end
    leaf(unpack(PAD, 1, k)) return 0
  end
  local r = rec(n - 1, k)
  return r
end
local lo, hi = 0, 2000
while lo < hi do
  local mid = math.floor((lo + hi + 1) / 2)
  reached = false
  pcall(rec, mid, 0)
  if reached then lo = mid else hi = mid - 1 end
end
local kmax = 0
for k = 100, 220 do reached = false pcall(rec, lo, k) if reached then kmax = k else break end end
local kwin = kmax - 5
lmode = 5
for j = 1, 3 do leaf() end
local function spin() local i = 0 while i ~= lim do i = i + 1 end end
for j = 1, 3 do spin() end
lim = -1
t.report(lo, kmax, kwin)
t.capnow(200)
t.gate()
local ok, e = pcall(rec, lo, kwin)
t.mark()
t.report(1, ok and 1 or 0, reached and 1 or 0, tostring(e))
spin()
