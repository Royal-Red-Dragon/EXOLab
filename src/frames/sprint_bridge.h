/* Scout sprint local-pilot bridge: seat and unit detection for optional Lua animation-variable controller.
 * No transform changes, no runtime memory patches and no animation writes.
 * Game build 25480438 only; otherwise fail closed (v0.4.6 gait remains).
 */
#ifndef SCOUT_SPRINT_BRIDGE_H
#define SCOUT_SPRINT_BRIDGE_H
#include <stdint.h>
static uintptr_t ss_game;
static uint32_t ss_avatar,ss_weapon_avatar,ss_scout_entity,ss_unit,ss_active_entity;
static uint32_t ss_script_mode,ss_script_updates;
static uint32_t ss_stamina_permille=1000, ss_stamina_flags;
HF_MOD_EXPORT void scout_sprint_stamina(uint32_t tenths,uint32_t flags){
 ss_stamina_permille=tenths;ss_stamina_flags=flags;
}

static uint32_t ss_lua_visited,ss_lua_alive,ss_lua_exos,ss_lua_var_matches;
HF_MOD_EXPORT void scout_sprint_lua_scan(uint32_t visited,uint32_t alive,uint32_t exos,uint32_t vars){
 ss_lua_visited=visited;ss_lua_alive=alive;ss_lua_exos=exos;ss_lua_var_matches=vars;
}
static float ss_poll,ss_log_age;
static uint32_t ss_reported_unavailable;
HF_MOD_EXPORT uint32_t scout_sprint_local_unit(void) { return 0; } /* legacy Lua writes DISABLED */
HF_MOD_EXPORT void scout_sprint_lua_report(uint32_t mode) {
    if(mode<=30) {ss_script_mode=mode;ss_script_updates++;}
}
static void ss_game_loaded(HfMod* mod,HfEvent e,void* u) {
 (void)e;(void)u;
 const HfApi* api=HF_API(mod);size_t ng=0,ne=0;
 uintptr_t g=api->module_base("game.dll",&ng);
 uintptr_t x=api->module_base("helldivers2.exe",&ne);
 if(g&&x&&ng==74727424u&&ne==60719104u){ss_game=g;
     api->log(mod,"EXOLAB SCOUT SPRINT: verified seat reader available; awaiting local Scout pilot and Lua addon");}
 else api->log(mod,"EXOLAB SCOUT SPRINT: seat reader disabled on this game build; stock Scout 1.5x fallback");
}
static void ss_player(HfMod* mod,const HfPlayerEvent* e,void* u) {
 (void)mod;(void)u;
 if(e&&e->local&&e->entity){ss_avatar=e->entity;ss_unit=0;ss_active_entity=0;}
}
static void ss_down(HfMod* mod,const HfPlayerEvent* e,void* u) {
 (void)mod;(void)u;
 if(e&&e->local){ss_avatar=ss_unit=ss_weapon_avatar=ss_active_entity=0;}
}
static void ss_weapon(HfMod* mod,const HfWeaponEvent* e,void* u) {
 (void)mod;(void)u;
 if(e&&e->avatar){ss_weapon_avatar=e->avatar;ss_avatar=e->avatar;}
}
static void ss_spawn(HfMod* mod,const HfSpawnEvent* e,void* u) {
 (void)u;
 if(!e||!frame_matches_chassis(e->resource)||!e->authority)return;
 ss_scout_entity=e->entity; /* Do not disturb current pilot on another call-in. */
 HF_API(mod)->log(mod,"EXOLAB SCOUT SPRINT: spawned Scout entity=%u",e->entity);
}
/* Match the occupied seat by entity resource, not the most recent spawn.
 * Unit/vehicle identity is validated by scout_entity_unit on each query.
 */
static uint32_t ss_occupied_unit(HfMod* mod,uint32_t* out_entity) {
 if(!ss_game||!ss_avatar)return 0;
 uintptr_t bus=0,manager=0,seaters=0,entries=0;
 uint32_t count=0;
 if(!scout_ptr(mod,ss_game+0x3326e68u,&bus)||
    !scout_read(mod,bus+7948u,&count,4)||count>512)return 0;
 for(uint32_t i=0;i<count&&!manager;i++){
  uint32_t type=0;uintptr_t candidate=0;
  if(scout_read(mod,bus+7952u+(uintptr_t)i*16+8,&type,4)&&type==117u&&
     scout_ptr(mod,bus+7952u+(uintptr_t)i*16,&candidate))manager=candidate;
 }
 if(!manager||!scout_read(mod,manager+12,&count,4)||count>4096||
    !scout_ptr(mod,manager+56,&seaters)||!scout_ptr(mod,manager+72,&entries))return 0;
 uint32_t matched_unit=0,matched_entity=0,matched_count=0;
 uint32_t solo_unit=0,solo_entity=0,solo_count=0;
 for(uint32_t i=0;i<count;i++){
  uintptr_t obj=0;uint32_t flags=0,avatar=0;
  if(!scout_ptr(mod,seaters+(uintptr_t)i*8,&obj)||
     !scout_read(mod,obj+20,&flags,4)||!(flags&1)||
     !scout_read(mod,obj+8,&avatar,4)||!avatar)continue;
  uint8_t row[64];
  if(!scout_read(mod,entries+(uintptr_t)i*64,row,64)||row[48])continue;
  uint32_t vehicle=0;for(int j=0;j<4;j++)vehicle|=(uint32_t)row[j]<<(8*j);
  if(!vehicle)continue;
  uint32_t unit=0;
  if(!scout_entity_unit(mod,vehicle,&unit))continue;
  solo_count++;solo_unit=unit;solo_entity=vehicle;
  if(avatar==ss_avatar||avatar==ss_weapon_avatar){
   matched_count++;matched_unit=unit;matched_entity=vehicle;
  }
 }
 if(matched_count==1){*out_entity=matched_entity;return matched_unit;}
 if(matched_count>1)return 0;
 if(solo_count==1&&HF_API(mod)->session){
  HfSession session={0};session.role=0xffffffffu;
  HF_API(mod)->session(mod,&session);
  if(session.role==HF_SESSION_SOLO){*out_entity=solo_entity;return solo_unit;}
 }
 return 0;
}
static void ss_tick(HfMod* mod,float dt,void* unused) {
 (void)unused;
 if(dt<=0.f||dt>1.f)return;
 ss_poll+=dt;ss_log_age+=dt;
 if(ss_poll>=0.15f){
  ss_poll=0.f;
  uint32_t entity=0;
  uint32_t next=ss_occupied_unit(mod,&entity);
  if(next!=ss_unit){
   if(next)HF_API(mod)->log(mod,"EXOLAB SCOUT NATIVE PILOT: entered entity=%u unit=%u",entity,next);
   else if(ss_unit)HF_API(mod)->log(mod,"EXOLAB SCOUT NATIVE PILOT: exited unit=%u",ss_unit);
   ss_unit=next;
  }
  ss_active_entity=next?entity:0;
 }
 /* SDK17 native controller owns stamina, animation and HUD diagnostics.
  * Old Lua counters are intentionally not logged; they are inactive. */
 if(ss_log_age>10.f)ss_log_age=0.f;
}
#endif
