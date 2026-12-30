#ifndef EXOLAB_GUIDANCE_RUNTIME_H
#define EXOLAB_GUIDANCE_RUNTIME_H
/* Internal adapter: uses the *proven* native Havok LOS and target selector
 * from spearhead_lock.h. No shared missile/guidance/flight state is modified.
 * All functions execute on the HellForge game thread, without recursion.
 */
#include "exolab_guidance_api.h"
static int eg_update_active;
static int eg_reset(ExoGuidanceTrack *st){
 if(!st||st->size<sizeof(*st))return 0;
 st->target_entity=0;st->state=EXOLAB_GUIDANCE_SEARCHING;
 st->progress=0.f;st->distance_m=0.f;st->rescan_s=0.f;
 for(int i=0;i<3;i++)st->target_point[i]=0.f;
 return 1;
}
static int eg_update(uint32_t arm,float dt,const ExoGuidanceParams *p,ExoGuidanceTrack *st){
 if(!p||!st||p->size<sizeof(*p)||st->size<sizeof(*st)||!arm||!sl_mod||!sl_game||!sl_ready||eg_update_active)return 0;
 if(!(dt>=0.f&&dt<=0.5f)||!(p->range_m>=20.f&&p->range_m<=800.f)||
    !(p->acquire_s>=0.05f&&p->acquire_s<=10.f)||p->profile<1||p->profile>3||
    (p->flags&~EXOLAB_GUIDANCE_IGNORE_TERRAIN))return 0;
 eg_update_active=1;
 /* Save all selector-shared state; external users do not take ownership
  * of the main Ballista's HUD contact, sensor settings or LOS budget. */
 const float save_range=sl_config_range,save_acquire=sl_config_acquire_s;
 const uint32_t save_profile=sl_config_profile,save_flags=sl_targeting_flags;
 const int save_uplink=sl_uplink_active,save_slot=sl_selector_slot;
 const uint32_t save_target=sl_target;
 const uint32_t save_budget=sl_native_los_budget;
 const uint32_t save_visual=sl_visible_offset_entity,save_last=sl_last_body_contact_entity;
 float save_visual_offset[3],save_last_offset[3];
 for(int i=0;i<3;i++){
  save_visual_offset[i]=sl_visible_target_offset[i];
  save_last_offset[i]=sl_last_body_contact_offset[i];
 }
 sl_config_range=p->range_m;sl_config_acquire_s=p->acquire_s;sl_config_profile=p->profile;
 sl_targeting_flags=p->flags;sl_uplink_active=0;sl_selector_slot=-1;
 sl_target=st->target_entity;sl_last_body_contact_entity=0;sl_visible_offset_entity=0;
 if(st->state<EXOLAB_GUIDANCE_SEARCHING||st->state>EXOLAB_GUIDANCE_LOCKED){
  st->target_entity=0;st->progress=0;st->state=EXOLAB_GUIDANCE_SEARCHING;st->rescan_s=0;
 }
 st->rescan_s-=dt;
 if(st->rescan_s<=0.f){
  sl_native_los_budget=48u;st->rescan_s=0.10f;
  float measured=0.f;uint32_t candidate=sl_choose_target(sl_mod,arm,&measured);
  if(candidate!=st->target_entity){st->progress=0.f;st->target_entity=candidate;}
  st->distance_m=candidate?measured:0.f;
  if(candidate){
   float pnt[3]={0};
   if(sl_valid_target(sl_mod,candidate,pnt)){
    if(sl_visible_offset_entity==candidate)
     for(int i=0;i<3;i++)pnt[i]+=sl_visible_target_offset[i];
    for(int i=0;i<3;i++)st->target_point[i]=pnt[i];
   }
  }
 }
 if(st->target_entity){
  st->progress+=dt/p->acquire_s;
  if(st->progress>=1.f){st->progress=1.f;st->state=EXOLAB_GUIDANCE_LOCKED;}
  else st->state=EXOLAB_GUIDANCE_ACQUIRING;
 }else{st->progress=0.f;st->state=EXOLAB_GUIDANCE_SEARCHING;}
 sl_config_range=save_range;sl_config_acquire_s=save_acquire;
 sl_config_profile=save_profile;sl_targeting_flags=save_flags;sl_uplink_active=save_uplink;
 sl_native_los_budget=save_budget;
 sl_visible_offset_entity=save_visual;sl_last_body_contact_entity=save_last;
 for(int i=0;i<3;i++){
  sl_visible_target_offset[i]=save_visual_offset[i];
  sl_last_body_contact_offset[i]=save_last_offset[i];
 }
 eg_update_active=0;return 1;
}
static int eg_effective(const char *id,ExoGuidanceEffective *out){
 if(!id||!out||out->size<sizeof(*out))return 0;
 int slot=sl_equipment_slot(id);
 if(slot<0 && sl_swarm_equipment_slot(id)>=0){
  out->range_m=sl_uplink_range(SL_SWARM_RANGE,sl_uplink_active);
  out->acquire_s=sl_uplink_acquire(SL_SWARM_LOCK_FIRST_S,sl_uplink_active);
  out->dead_zone_m=0.f;
  out->profile=0;
  out->terrain_los_required=!(sl_uplink_active==1 || (sl_targeting_flags&SL_TARGET_NO_OCCLUSION));
  out->uplink_active=sl_uplink_active==1;out->reserved=0;
  return 1;
 }
 if(slot<0)return 0;
 out->range_m=sl_uplink_range(sl_weapon_ranges[slot],sl_uplink_active);
 out->acquire_s=sl_uplink_acquire(sl_weapon_acquire_s[slot],sl_uplink_active);
 out->dead_zone_m=sl_weapon_dead_zones[slot];
 out->profile=sl_weapon_profiles[slot];
 out->terrain_los_required=(sl_uplink_active||(sl_targeting_flags&SL_TARGET_NO_OCCLUSION)||sl_weapon_los_bypass[slot])?0u:1u;
 out->uplink_active=sl_uplink_active==1?1u:0u;out->reserved=0;
 return 1;
}
static const ExoGuidanceApi eg_api={sizeof(ExoGuidanceApi),EXOLAB_GUIDANCE_ABI,
 eg_update,eg_reset,eg_effective};
__declspec(dllexport) const ExoGuidanceApi *exolab_guidance_get_api(uint32_t version){
 return version==EXOLAB_GUIDANCE_ABI?&eg_api:0;
}
#endif
