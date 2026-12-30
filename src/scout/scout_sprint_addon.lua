-- HD2-Addon: mods/somethinglurks/exo45s_scout/sprint
local sr=rawget(_G,'stingray')
local okffi,ffi=pcall(require,'ffi')
if not (okffi and ffi and sr and sr.Keyboard) then return end
pcall(ffi.cdef,[[
void *scout_module(const char *) __asm__("GetModuleHandleA");
void *scout_symbol(void *,const char *) __asm__("GetProcAddress");
short GetAsyncKeyState(int vkey);
unsigned long GetModuleFileNameA(void *,char *,unsigned long);
typedef struct {unsigned int cbSize; unsigned int flags; void* hCursor; long px,py;} SCOUT_CURSORINFO;
int GetCursorInfo(SCOUT_CURSORINFO*);
]])
local native, binding_down
local K=sr.Keyboard
local keys={}
local function button(name)
local id=keys[name]
if id==nil then
local getter=K.button_index or K.button_id
local ok,v=false,nil
if type(getter)=='function' then ok,v=pcall(getter,name) end
id=(ok and type(v)=='number' and v>=0 and v<512) and v or false
keys[name]=id
end
if id==false then return false,false end
local getter=K.down or K.button
if type(getter)~='function' then return false,false end
local ok,v=pcall(getter,id)
if not ok then return false,false end
return v==true or v==1,true
end
local function connect()
if native then return true end
local ok,m=pcall(function()return ffi.C.scout_module('mechlab.dll')end)
if not ok or m==nil then return false end
local ok2,s=pcall(function()return ffi.C.scout_symbol(m,'scout_native_input')end)
if not ok2 or s==nil then return false end
local bind=ffi.C.scout_symbol(m,'exolab_binding_down')
if bind~=nil then binding_down=ffi.cast('int (*)(unsigned int)',bind) end
native=ffi.cast('void (*)(uint32_t)',s)
return true
end
local escape_prev=false
local pause_toggle=false
local function pausemenu()
 local ok,pressed=pcall(function()return ffi.C.GetAsyncKeyState(0x1B)<0 end)
 local down=ok and pressed or false
 if down and not escape_prev then pause_toggle=not pause_toggle end
 escape_prev=down
 return pause_toggle
end
local function poll()
if not connect() then return end
local s1,a1=button('left shift')
local s2,a2=button('right shift')
local w,aw=button('w')
local s,as=button('s')
local a,aa=button('a')
local d,ad=button('d')
local space=button('space')
local jumpok,jumpstate=pcall(function()return ffi.C.GetAsyncKeyState(0x20)end)
if jumpok and type(jumpstate)=='number' and jumpstate<0 then space=true end
local sprint=s1 or s2
if binding_down then sprint=binding_down(1)==1; space=binding_down(2)==1 end
local good=(binding_down~=nil or a1 or a2) and aw and as and aa and ad
local flags=(sprint and 1 or 0)+((w and not (s or a or d)) and 2 or 0)+(good and 4 or 0)+(space and 16 or 0)
+(w and 32 or 0)+(s and 64 or 0)+(a and 128 or 0)+(d and 256 or 0)+(pausemenu() and 512 or 0)
pcall(native,flags)
end
local visfn,visbuf
local vislogged={}
local function vis_once(tag,code,detail)
 if vislogged[tag] then return end
 vislogged[tag]=true
 local ok,m=pcall(function()return ffi.C.scout_module('mechlab.dll')end)
 if not ok or m==nil then print('SCOUT VFX BRIDGE: native DLL missing for '..tag); return end
 local good,s=pcall(function()return ffi.C.scout_symbol(m,'scout_native_vfx_report')end)
 if not good or s==nil then print('SCOUT VFX BRIDGE: report export missing for '..tag);return end
 local f=ffi.cast('void (*)(uint32_t,uint32_t)',s)
 pcall(f,code,detail or 0)
end
vis_once('lua_loaded',90,0)
local visplace,vissize=1,1
local visplacements={{name='upper rear',up=3.35,back=-1.15,spread=0.92}}
local vissizes={2.6}
local visworld,vismode,visunit=nil,0,0
local vislist={}
local visbad,vismessage=false,false
local visretry=0
local visfailures=0
local visage,viswatch=0,0
local visrestarts=0
local visnames={
[1]='a4bd1ec9a1eb0741', -- dodge boost
[2]='a4bd1ec9a1eb0741', -- ignition / vertical lift
[3]='a4bd1ec9a1eb0741', -- powered ascent
[4]='a4bd1ec9a1eb0741', -- fuel-free controlled descent
[5]='1d5b667c928cac38'  -- original touchdown puff
}
local visreportfn,visreport_disabled
local function visreport(code,detail)
if visreport_disabled then return end
if not visreportfn then
local ok,m=pcall(function()return ffi.C.scout_module('mechlab.dll')end)
if not ok or m==nil then return end
local ok2,s=pcall(function()return ffi.C.scout_symbol(m,'scout_native_vfx_report')end)
if not ok2 or s==nil then visreport_disabled=true;return end
visreportfn=ffi.cast('void (*)(uint32_t,uint32_t)',s)
end
pcall(visreportfn,code,detail or 0)
end
local function visnote(v)
if not vismessage then print('SCOUT VFX LUA: '..tostring(v));vismessage=true end
end
local function visclear()
if visworld and sr.World and type(sr.World.stop_spawning_particles)=='function' then
for _,id in ipairs(vislist) do pcall(sr.World.stop_spawning_particles,visworld,id) end
end
vislist={};visage=0;viswatch=0
end
local function visstop()
visclear();vismode=0;visunit=0
end
local function visrecover(code,reason)
visfailures=visfailures+1
visreport(code,visfailures)
if visfailures<=3 or visfailures%8==0 then
print('SCOUT VFX LUA: recoverable error '..tostring(reason)..' # '..visfailures)
end
visstop()
visretry=math.min(3.0,0.35+visfailures*0.15)
end
local function visconnect()
 if visfn then return true end
 local ok,m=pcall(function()return ffi.C.scout_module('mechlab.dll')end)
 if not ok or m==nil then vis_once('dll_missing',91,0);return false end
 local ok2,s=pcall(function()return ffi.C.scout_symbol(m,'scout_native_vfx_socket_snapshot')end)
 if not ok2 or s==nil then vis_once('snapshot_missing',92,0);return false end
 -- Reusing a previously-defined FFI type is safe; redefining one can fail.
 pcall(ffi.cdef,[[typedef struct { unsigned int entity,unit,mode,ready;
  float xyz[3],right[2],forward[2],jet[2][3];
  uint32_t jet_mask; } ScoutVFXSocketSnapshot;]])
 local bufok,buf=pcall(ffi.new,'ScoutVFXSocketSnapshot[1]')
 if not bufok then vis_once('ffi_struct_unavailable',93,0);return false end
 local castok,fn=pcall(ffi.cast,'int (*)(ScoutVFXSocketSnapshot *)',s)
 if not castok then vis_once('ffi_cast_failed',94,0);return false end
 visbuf=buf;visfn=fn
 vis_once('snapshot_connected',95,0)
 return true
end
local function socket_position(v,side)
local mask=tonumber(v.jet_mask) or 0
local i=side<0 and 0 or 1
local present=(i==0 and mask%2==1) or (i==1 and mask>=2)
if not present then return nil end
local jet=v.jet[i]
return sr.Vector3(tonumber(jet[0]),tonumber(jet[1]),tonumber(jet[2]))
end
local function vispos(v,side,on_ground)
if not on_ground then
 local ok,position=pcall(socket_position,v,side)
 if ok and position then return position end
 if not ok then vis_once('socket_position_fallback',102,0) end
end
local x,y,z=v.xyz[0],v.xyz[1],v.xyz[2]
local a=visplacements[visplace]
local back=on_ground and 0.2 or a.back
local up=on_ground and 0.14 or a.up
local spread=on_ground and 0.48 or a.spread
local xr=spread*side
return sr.Vector3(x+v.right[0]*xr+v.forward[0]*back,
y+v.right[1]*xr+v.forward[1]*back,z+up)
end
local function visfactor(mode)
if mode==1 then return 2.6 end -- largest tested scale for boost
local n=vissizes[vissize]
if mode==5 and n>1.5 then return 1.5 end
return n
end
local function viscreate(world,name,position,mode)
local res=sr.IdString64.from_hex(name)
local n=visfactor(mode)
local ok,id=pcall(sr.World.create_particles,world,res,position,nil,sr.Vector3(n,n,n))
if ok and type(id)=='number' then return id end
local ok2,id2=pcall(sr.World.create_particles,world,res,position)
if ok2 and type(id2)=='number' then return id2 end
return nil
end
local function vismove(world,id,position,mode)
local n=visfactor(mode)
local ok=pcall(sr.World.move_particles,world,id,position,nil,sr.Vector3(n,n,n))
if ok then return true end
return pcall(sr.World.move_particles,world,id,position)
end
local function vistick(dt)
dt=type(dt)=='number' and math.max(0,math.min(dt,0.3)) or 0.02
if visbad or not visconnect() then return end
if visretry>0 then visretry=visretry-dt;return end
local ok,r=pcall(visfn,visbuf)
if not ok or r~=1 then visstop();return end
local v=visbuf[0]
local mode=tonumber(v.mode)
if tonumber(v.ready)~=1 then
 vis_once('snapshot_not_ready',96,tonumber(v.ready) or 0)
 visstop();return
end
if mode>0 then vis_once('active_mode_received',97,mode) end
if not sr.World or type(sr.World.create_particles)~='function' or
type(sr.World.move_particles)~='function' or
type(sr.World.stop_spawning_particles)~='function' or
not sr.IdString64 or type(sr.IdString64.from_hex)~='function' or
not sr.Application or type(sr.Application.main_world)~='function' then
visnote('required Stingray particle API unavailable')
visreport(8,0);vis_once('particle_api_missing',99,0);visbad=true;visstop();return
end
local wok,world=pcall(sr.Application.main_world)
if not wok or not world then visstop();return end
if visworld~=world or visunit~=tonumber(v.unit) or vismode~=mode then
visstop();visworld=world;visunit=tonumber(v.unit);vismode=mode
if mode==0 then return end
-- Stay in the same world that generated the current Scout snapshot.
-- Move the two emitters with their authored nozzle poses.
local name=visnames[mode]
for _,side in ipairs({-1,1}) do
local pos=vispos(v,side,mode==5)
local id=viscreate(world,name,pos,mode)
if not id then
visrecover(4,'create_particles '..tostring(name))
return
end
vislist[#vislist+1]=id
end
vis_once('emitters_created',98,mode)
visfailures=0
print('SCOUT VFX LUA: mode='..mode..' particle='..name..' scale='..visfactor(mode))
end
if mode==0 then return end
visage=visage+dt
viswatch=viswatch+dt
if (mode==3 or mode==4) and visage>0.55 and viswatch>=0.24 then
viswatch=0
local checked=0
local inactive=false
if type(sr.World.are_particles_playing)=='function' then
for _,id in ipairs(vislist) do
local alive_ok,alive=pcall(sr.World.are_particles_playing,world,id)
if alive_ok and type(alive)=='boolean' then
checked=checked+1
if not alive then inactive=true end
end
end
end
if inactive or (checked==0 and visage>=2.5) then
visrestarts=visrestarts+1
visreport(6,visrestarts)
if visrestarts<=3 or visrestarts%10==0 then
print('SCOUT VFX LUA: refreshing finite thruster emitter '..visrestarts)
end
visclear();vismode=-1
return -- next update recreates the two particles cleanly
end
end
for i,id in ipairs(vislist) do
local side=(i==1) and -1 or 1
if not vismove(world,id,vispos(v,side,mode==5),mode) then
visrecover(5,'move_particles')
return
end
vis_once('emitter_position_update',101,mode)
end
end


local remote_vis={}
local remote_vis_fn
local function remote_vis_stop(slot)
 if slot.world then
  for _,id in pairs(slot.emitters) do
   pcall(sr.World.stop_spawning_particles,slot.world,id)
  end
 end
 slot.world=nil;slot.emitters={};slot.unit=0;slot.mode=0;slot.age=0
end
local function remote_vistick(dt)
 if visbad or not visconnect() then return end
 if not remote_vis_fn then
  local module=ffi.C.scout_module('mechlab.dll')
  if module==nil then return end
  local address=ffi.C.scout_symbol(module,'scout_native_remote_vfx')
  if address==nil then return end
  remote_vis_fn=ffi.cast('int (*)(unsigned int, ScoutVFXSocketSnapshot *)',address)
 end
 if not sr.World or not sr.Application or type(sr.Application.main_world)~='function' then return end
 local world=sr.Application.main_world()
 for i=1,3 do
  local slot=remote_vis[i]
  if not slot then slot={emitters={},age=0};remote_vis[i]=slot end
  local active=remote_vis_fn(i-1,visbuf)==1
  local v=visbuf[0]
  local unit=active and tonumber(v.unit) or 0
  local mode=active and tonumber(v.mode) or 0
  if not world or not active or mode==0 or slot.world~=world or
     slot.unit~=unit or slot.mode~=mode or ((mode==3 or mode==4) and slot.age>1.5) then
   remote_vis_stop(slot)
   if world and unit~=0 and mode~=0 then
    slot.world=world;slot.unit=unit;slot.mode=mode
    for _,side in ipairs({-1,1}) do
     local id=viscreate(world,visnames[mode],vispos(v,side,mode==5),mode)
     if id then slot.emitters[side]=id end
    end
   end
  end
  if slot.world then
   slot.age=slot.age+(tonumber(dt) or .02)
   for side,id in pairs(slot.emitters) do
    vismove(world,id,vispos(v,side,mode==5),mode)
   end
  end
 end
end

-- Reactor heat audio is by native Wwise events only.

local previous=rawget(_G,'update')
rawset(_G,'update',function(dt,...)
local result
if type(previous)=='function' then result=previous(dt,...) end
pcall(poll)
-- no WinMM or Lua Wwise calls
pcall(remote_vistick,dt)
local vok,verr=pcall(vistick,dt)
if not vok then
visrecover(7,'unhandled Lua error '..tostring(verr))
end
return result
end)
