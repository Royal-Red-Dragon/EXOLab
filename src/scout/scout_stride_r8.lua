-- HD2-Addon: mods/somethinglurks/exolab/scout_stride_r8
-- Native movement owns eligibility, heat and acceleration. Only change the
-- graph at the two crossing points, retaining the current layer times.
local sr=rawget(_G,"stingray")
if not sr or not sr.Unit or not sr.World or not sr.Application then return end
local U=sr.Unit
local ok,ffi=pcall(require,"ffi")
if not ok then return end
ffi.cdef[[
void *ex8_module(const char*) __asm__("GetModuleHandleA");
void *ex8_proc(void*,const char*) __asm__("GetProcAddress");
]]
local read,reply
local walk="somethinglurks/exolab/scout/shoulder_mounts/state_machine"
local bound="somethinglurks/exolab/scout/sprint_r8"
local function connect()
 local mod=ffi.C.ex8_module("mechlab.dll")
 if mod==nil then return end
 local a,b=ffi.C.ex8_proc(mod,"exolab_sc8_get"),ffi.C.ex8_proc(mod,"exolab_sc8_ack")
 if a==nil or b==nil then return end
 reply=ffi.cast("void (*)(uint32_t,uint32_t,uint32_t)",b)
 for _,key in ipairs({"alive","animation_get_state","animation_set_state","animation_get_variable","animation_set_variable","set_animation_state_machine"}) do
  if type(U[key])~="function" then reply(4,0,4);return false end
 end
 read=ffi.cast("uint32_t (*)(uint32_t)",a)
 reply(4,0,3)
 return true
end
local function capture(...)return {n=select("#",...),...} end
local function save(u)
 local snap={state=capture(U.animation_get_state(u)),vars={}}
 if snap.state.n==0 then error("no layers") end
 if U.animation_get_seeds and U.animation_set_seeds then snap.seeds=capture(U.animation_get_seeds(u)) end
 local first,last=1,7
 if U.animation_find_variable then
  local found,index=pcall(U.animation_find_variable,u,"exolab_walk_divisor")
  if found and index==8 then last=8 elseif found and index==7 then first=0 end
 end
 for n=first,last do
  local value=U.animation_get_variable(u,n)
  if type(value)~="number" then error("no graph variable") end
  snap.vars[n]=value
 end
 return snap
end
local function apply(u,snap,name)
 if U.set_animation_state_machine(u,name)==false then error("graph unavailable") end
 for n,v in pairs(snap.vars) do U.animation_set_variable(u,n,v) end
 U.animation_set_state(u,unpack(snap.state,1,snap.state.n))
 if snap.seeds then U.animation_set_seeds(u,unpack(snap.seeds,1,snap.seeds.n)) end
end
local function switch(u,name)
 local valid,snap=pcall(save,u)
 if not valid then return false end
 if pcall(apply,u,snap,name) then return true end
 pcall(apply,u,snap,walk)
 return false
end
local misses={}
local lastWorld,cache,active,failed,delay=nil,{},{},{},0
local function step(dt)
 local world=sr.Application.main_world()
 if world~=lastWorld then
  for slot,id in pairs(active) do reply(slot,id,7) end
  misses={}
  cache,active,failed,lastWorld,delay={},{},{},world,0
 end
 if not world then return end
 local desired={}
 local missing=false
 for slot=0,3 do
  local id=tonumber(read(slot))
  if id~=0 then
   desired[slot]=id
   if not cache[id] and not failed[id] then missing=true end
  end
 end
 for slot,id in pairs(active) do
  if desired[slot]~=id or not U.alive(cache[id]) then
   local live=U.alive(cache[id])
   local restored=live and switch(cache[id],walk)
   reply(slot,id,restored and 1 or (live and 6 or 7))
   if not live then cache[id]=nil end
   active[slot]=nil
  end
 end
 delay=delay-(tonumber(dt) or .016)
 if missing and delay<=0 then
  delay=.25
  local wanted={}
  for _,id in pairs(desired) do wanted[id]=true end
  for _,u in pairs(sr.World.units(world) or {}) do
   local id=tonumber(ffi.cast("uintptr_t",u))
   if id and wanted[id] and U.alive(u) then cache[id]=u;wanted[id]=nil end
   if next(wanted)==nil then break end
  end
  for id in pairs(wanted) do
   misses[id]=(misses[id] or 0)+1
   if misses[id]==4 then reply(4,id,5) end
  end
 end
 for slot,id in pairs(desired) do
  if not active[slot] and not failed[id] and cache[id] and U.alive(cache[id]) and read(slot)==id then
   if switch(cache[id],bound) then
    active[slot]=id;reply(slot,id,2)
   else
    failed[id]=true;reply(slot,id,6)
   end
  end
 end
end
local prior=rawget(_G,"update")
local disabled,wait=false,0
_G.update=function(dt,...)
 local result
 if type(prior)=="function" then result=prior(dt,...) end
 if not disabled then
  if not read then
   wait=wait-(tonumber(dt) or .016)
   if wait<=0 then wait=1;local success,ready=pcall(connect);disabled=not success or ready==false end
  end
  if read and not pcall(step,dt) then
   for slot,id in pairs(active) do pcall(switch,cache[id],walk);reply(slot,id,6) end
   reply(4,0,5);disabled=true
  end
 end
 return result
end

