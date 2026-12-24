-- The formats shipped scripts use for a fraction: %0.2f and %.3f. Exact ties, both signs, then draws of every size.
local function show(x) print(string.format("%0.2f %.3f", x, x)) end
for i = -400, 400 do show(i / 8) show(i / 16) show(i / 1000) end
for _, x in ipairs{0, -0, 1e-30, 0.005, 0.0005, 0.995, 9.995, 99.995, 0.9995, 16777216, 8388607.5, 1e10, 1/0, -1/0, 0/0} do show(x) show(-x) end
math.randomseed(11)
for i = 1, 6000 do show((math.random() - 0.5) * 2 ^ math.random(-12, 40)) end
