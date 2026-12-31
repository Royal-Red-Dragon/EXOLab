from pathlib import Path
import ctypes as c
import os, sys
d=Path(__file__).resolve().parents[2]
os.chdir(d)
dll=c.CDLL(str((d/'mechlab.dll').resolve()))
assert dll.exolab_sc8_get(0)==0 and dll.exolab_sc8_get(4)==0
dll.exolab_sc8_ack(4,0,3)
lua=c.CDLL(str(Path(sys.argv[1]).resolve()))
p=c.c_void_p
lua.luaL_newstate.restype=p
L=p(lua.luaL_newstate())
lua.luaL_openlibs(L)
lua.lua_tolstring.restype=c.c_char_p
def run(script):
 if lua.luaL_loadstring(L,script.encode()) or lua.lua_pcall(L,0,0,0):
  raise RuntimeError(lua.lua_tolstring(L,-1,None))
run("""
local ffi=require('ffi')
local mod=ffi.load('./mechlab.dll')
local U={}
world={}
desired={}
acks={}
swaps={}
scans=0
local function read(i) return desired[i] or 0 end
local function ack(i,u,s) acks[i]=s end
package.loaded.ffi={cdef=function() end,cast=function(_,v)return v end,C={ex8_module=function()return 1 end,ex8_proc=function(_,key)if key=='exolab_sc8_get' then return read else return ack end end}}
stingray={Unit=U,World={units=function()scans=scans+1;return {22,1,333,6076,101} end},Application={main_world=function()return world end}}
dead={}
U.alive=function(u)return not dead[u] end
U.animation_get_state=function(u)return 8,nil,.33 end
U.animation_set_state=function(u,a,b,c)assert(a==8 and b==nil and c==.33)end
U.animation_get_seeds=function()return 4,5 end
U.animation_set_seeds=function(u,a,b)assert(a==4 and b==5)end
U.animation_find_variable=function()return 8 end
U.animation_get_variable=function(u,n)assert(n>=1 and n<=8);return n+.25 end
U.animation_set_variable=function(u,n,v)assert(v==n+.25)end
U.set_animation_state_machine=function(u,g)
 assert(u==6076 or u==101 or u==333)
 if u==333 and g:find("sprint") then error("graph unavailable") end
 swaps[#swaps+1]=g
end
""")
run(Path('src/scout/scout_stride_r8.lua').read_text())
run("""
function tick() update(.3) end
tick();assert(acks[4]==3 and #swaps==0 and scans==0)
desired[0]=6076;tick();assert(acks[0]==2 and #swaps==1 and swaps[1]:find("sprint"))
for i=1,60 do tick() end
assert(#swaps==1 and scans==1)
desired[1]=101;tick();assert(acks[1]==2 and #swaps==2)
desired[0]=0;tick();assert(acks[0]==1 and #swaps==3 and swaps[3]:find('shoulder_mounts'))
dead[101]=true;tick();assert(acks[1]==7 and #swaps==3)
desired[1]=0;desired[0]=333;tick();assert(acks[0]==6 and #swaps==4)
tick();assert(#swaps==4)
desired[0]=6076;tick();assert(acks[0]==2)
world=nil;tick();assert(acks[0]==7)
""")
lua.lua_close(L)
print("PASS Lua: idle, sprint, hold, peer, restore, despawn, failure, retry suppression, world reset")

