-- What a 64-bit build, a PC's conversions and the C library's random numbers could change.
local texts = { "0xFFFFFFFF", "0x100000000", "0xFFFFFFFFFFFFFFFFFF", "0x0", "-0x10", "-0x1FFFFFFFF", " 0x7fffffff ", "0x", "0xg" }
for _, t in ipairs(texts) do print("text", t, tonumber(t), pcall(function() return t + 0 end)) end
for _, t in ipairs({ "ffffffff", "100000000", "-1", "-ffffffff", "-100000000", "  -7f", "zz", "7g", "", "-" }) do
  print("base 16", t, pcall(tonumber, t, 16))
  print("base 36", t, pcall(tonumber, t, 36))
end
print("base 2", tonumber(string.rep("1", 32), 2), tonumber(string.rep("1", 33), 2), tonumber("-" .. string.rep("1", 70), 2))
print("literals", 0xFFFFFFFF, 0x80000000, 0x123456789)

local huge = { 2^31, -2^31, 2^31 - 128, -2^31 - 256, 2^32, 1e20, -1e20, math.huge, -math.huge, 0/0, -(0/0), 0.99, -0.99 }
for _, v in ipairs(huge) do
  print("number", v, pcall(string.format, "%d %i %u %x %X %o", v, v, v, v, v, v))
  print("sub", v, pcall(string.sub, "samus", v), pcall(string.sub, "samus", 1, v), pcall(string.sub, "samus", v, v))
  print("byte", v, pcall(string.byte, "samus", v), pcall(string.byte, "samus", 1, v))
  print("find", v, pcall(string.find, "samus", "s", v))
  print("select", v, pcall(select, v, "a", "b"))
  print("unpack", v, pcall(unpack, { 1, 2 }, v, v))
  print("rep", v, v < 1000 and #string.rep("ab", v))
  print("base", v, pcall(tonumber, "10", v))
  print("ldexp", v, math.ldexp(1.5, v), math.ldexp(v, 2), math.ldexp(v, -2), math.frexp(v))
  print("char", v, v ~= v or pcall(string.char, v))
  print("concat", v, pcall(table.concat, { "a", "b" }, "-", v, v))
  local t = { [1] = "one", [v == v and v or 0] = "v" }
  print("key", v, t[v], t[1], #t, next(t))
  print("insert", v, v > 0 and pcall(table.insert, {}, v, "x"))
end

-- Too small for a float's usual form: the game's mode makes it 0.
local small = 2^-126
for i = 1, 4 do
  print("small", i, small, small == 0, small / 2, small / 2 == 0, small * 0.75, small - small * 1.5, -small / 2,
        math.floor(-small / 2), math.sqrt(small), math.abs(small / 4), small % 3, math.fmod(small, 3), math.frexp(small))
  small = small / 2
end
print("text", tonumber("1e-40"), tonumber("1e-40") == 0, tonumber("1.17549435e-38"), 1e-45 * 1e10)

for _, seed in ipairs({ 1, 0, -1, 42, 2^31, 123456.78 }) do
  math.randomseed(seed)
  for i = 1, 40 do
    print("random", seed, i, math.random(), math.random(6), math.random(-3, 3), math.random(1, 2^24), math.random(-2^31, 2^31))
  end
end
print(pcall(math.random, 0), pcall(math.random, 2, 1), pcall(math.random, 1, 2, 3))

local f = loadstring("local a, b = ... return a + b, 'text', 0.1, true, nil, function(x) return x and a or b end")
local again = loadstring(string.dump(f))
print("dump", #string.dump(f), string.dump(f) == string.dump(again), again(1, 2))
print("sizes", collectgarbage("count") > 0, collectgarbage("collect"))
for i = 10000000, 10000100 do print("digits", i, i * 1.5, i / 3, -i, i * 1e-12, i * 1e25) end
