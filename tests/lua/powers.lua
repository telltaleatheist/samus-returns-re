-- The only power a shipped script takes is a square. The game's powf doesn't always give the nearest float.
math.randomseed(7)
for i = 1, 1500 do
  local x = (math.random() - 0.5) * 2 ^ math.random(-40, 40)
  print("pow", x, x ^ 2)
end
for i = 0, 1500 do print(i, i ^ 2) end
