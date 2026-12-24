local nan=0/0; local inf=1/0
local v={0,-0,1,-1,0.1,-0.1,1.5,2.5,-2.5,7,16777216,16777217,1e10,-1e10,2147483647,2147483648,4294967296,1e38,1e-40,1e-38,inf,-inf,nan,3,0.3333333}
for i=1,#v do local a=v[i]
 print(i,a,-a,tostring(a),a==a,a~=a)
 for j=1,#v do local b=v[j]
  print(i,j,a+b,a-b,a*b,a/b,a%b,a<b,a<=b,a>b,a>=b,a==b,math.max(a,b),math.min(a,b)) end
 print(math.floor(a),math.ceil(a),math.abs(a),math.sqrt(a),pcall(math.frexp,a))
 print(pcall(string.format,"%d %5.2f %g %e %i %c",a,a,a,a,a,65))
 print(pcall(string.format,"%x %u %o %X",a,a,a,a)) end
for _,s in ipairs{"0x10","0xffffffff","0x1p4"," 12 ","1e5","1e","","  ","1 2","0x","-0x10",".5","5.","inf","nan","1e400","1e-400","123456789012"} do print(s,tonumber(s),pcall(function() return s+0 end)) end
for b=2,36 do print(tonumber("10",b),tonumber("zz",b),tonumber("7f",b)) end
local t={}; print(pcall(function() t[nan]=1 end)); print(pcall(function() t[nil]=1 end)); print(t[nan])
print(pcall(rawset,t,nan,1)); print(pcall(function() return {[nan]=1} end)); print(pcall(next,t,"no"))
for i=1,3,0.5 do io=i; print(i) end; for i=3,1,-0.7 do print(i) end; for i=1,nan do print("never") end; print(pcall(function() for i=1,"x" do end end))
for i=1,2^24+1,2^22 do print(i) end
math.randomseed(42)
