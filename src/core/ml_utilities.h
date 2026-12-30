#ifndef EXOLAB_ML_UTILITIES_H
#define EXOLAB_ML_UTILITIES_H

static int ml_smoke_selected(const MlProfile *p){
 if(!p)return 0;
 if(!ml_is_builtin_frame(p->frame_id))return 0;
 for(int f=0;f<g_frame_count;f++)if(ml_equal(g_frames[f].id,p->frame_id)){
  for(int i=0;i<g_frames[f].slots;i++)
   if(ml_equal(p->item_ids[i],ML_SMOKE_UTILITY_ID)){
    if(ml_equal(g_frames[f].slot[i].id,"utility.1"))return 1;
    if(ml_equal(g_frames[f].slot[i].id,"utility.2"))return 2;
   }
  break;
 }
 return 0;
}
/* Like Smoke, the launcher's permission derives from the active, SAVED
 * profile. A newly edited F6 draft does not grant an in-mission utility. */
static int ml_stratagem_selected(const MlProfile *p){
 if(!p)return 0;
 if(!ml_is_builtin_frame(p->frame_id))return 0;
 for(int f=0;f<g_frame_count;f++)if(ml_equal(g_frames[f].id,p->frame_id)){
  for(int i=0;i<g_frames[f].slots;i++)
   if(ml_equal(g_frames[f].slot[i].id,"utility.1"))
    return ml_equal(p->item_ids[i],ML_EXO_STRATAGEM_UTILITY_ID);
  break;
 }
 return 0;
}
/* Stingray node positions are already mapped and worked in v0.13.9.
 * The unsupported WorldPose/WorldRotation exports are deliberately NOT used.
 * 84 = attach_turret_l, 83 = attach_turret_r on our Patriot-based frames.
 * Derive a horizontal right vector from the two weapon-mount nodes, then
 * apply the observed 150-degree CW calibration to align with chassis forward.
 * Return 1 for a true facing-relative fan, 2 for the safe central-smoke
 * fallback (still four timed bursts), and 0 for an unavailable root. */
static int ml_smoke_read_node(HfMod*mod,uint32_t unit,int32_t node,float out[3]){
 const HfApi*a=HF_API(mod);
 if(!g_smoke_world_position||!a->read)return 0;
 const float*p=g_smoke_world_position(unit,node);
 if(!p||a->read((uintptr_t)p,out,sizeof(float)*3)!=0)return 0;
 for(int i=0;i<3;i++)if(!(out[i]==out[i])||out[i]<-10000.f||out[i]>10000.f)return 0;
 return 1;
}
int exolab_utility_camera(HfMod *mod,float view[16],float *focal);
static int ml_utility_node_position(HfMod *mod,uint32_t unit,uint32_t hash,float out[3]){
 HfFn_UnitHasNode has=hf_fn_UnitHasNode(mod);
 HfFn_UnitNode node=hf_fn_UnitNode(mod);
 if(!has || !node || !has(unit,hash))return 0;
 uint32_t index=node(unit,hash);
 return index!=UINT32_MAX && ml_smoke_read_node(mod,unit,(int32_t)index,out);
}
static int ml_smoke_get_basis(HfMod*mod,uint32_t unit,float root[3],float facing[2]){
 if(!unit||!g_smoke_unit_lookup||!g_smoke_unit_lookup(unit))return 0;
 if(!ml_smoke_read_node(mod,unit,0,root))return 0;
 float left[3],right[3];
 if(ml_utility_node_position(mod,unit,0x200271aau,left) && /* attach_turret_l */
    ml_utility_node_position(mod,unit,0x61d3e610u,right)){ /* attach_turret_r */
  float x=right[0]-left[0],y=right[1]-left[1],length2=x*x+y*y;
  if(length2>.09f && length2<225.f){
   float magnitude=__builtin_sqrtf(length2);
   facing[0]=-y/magnitude;facing[1]=x/magnitude;
   return 1;
  }
 }
 if(ml_smoke_read_node(mod,unit,84,left)&&
    ml_smoke_read_node(mod,unit,83,right)&&
    ml_smoke_mount_facing(left,right,facing))return 1;
 /* The previous single-burst smoke worked from the root. Preserve an
  * operational countermeasure if a different frame has missing mounts.
  * With zero axes, all four smoke detonations overlap near the chassis. */
 facing[0]=0.f;facing[1]=0.f;
 return 2;
}
int exolab_rig_socket_pose(HfMod*,uint32_t,uint32_t,float[16]);

/* Snapshot the four authored tube axes at activation. The effects are placed
 * downrange in the horizontal plane at the existing cloud height. */
static int ml_spread_salvo(HfMod *mod,uint32_t entity,uint32_t unit,float range,float height,float out[4][3]){
 static const uint32_t tubes[4]={
  0x7c17722cu, 0x44f9a662u,
  0x3c8bb135u, 0xed174db7u
 };
 const uint32_t launcher=ml_equipment_spread_model(mod,entity,unit);
 if(!launcher)return 0;
 for(unsigned i=0;i<4;i++){
  _Alignas(16) float pose[16];
  if(!exolab_rig_socket_pose(mod,launcher,tubes[i],pose))return 0;
  /* The imported launch nodes point along local +Z. */
  const float length2=pose[8]*pose[8]+pose[9]*pose[9];
  if(!(length2>.01f && length2<100.f))return 0;
  const float distance=range/__builtin_sqrtf(length2);
  out[i][0]=pose[12]+pose[8]*distance;
  out[i][1]=pose[13]+pose[9]*distance;
  out[i][2]=height;
 }
 return 1;
}
#include "ml_prometheus_death.h"
static int ml_meltdown(void *context,uint32_t entity,uint32_t unit){
 HfMod *mod=context;
 const HfApi *api=HF_API(mod);
 MlTurretEntity d;
 float point[3];
 if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&d) ||
    !exolab_chassis_frame(d.resource) || d.unit!=unit)return 1;
 if(ml_coop_role==HF_SESSION_JOINER){
  if(ml_meltdown_ack_entity==entity && ml_meltdown_ack_unit==unit)return 1;
  if(ml_coop_clock>=ml_meltdown_request_at &&
     ml_coop_utility_send(mod,ML_COOP_MELTDOWN,d.network,NULL))
   ml_meltdown_request_at=ml_coop_clock+.5f;
  return 0;
 }
 if(!ml_smoke_read_node(mod,unit,0,point)){
  api->log(mod,"EXOLAB PROMETHEUS: unit=%u root position unavailable",unit);
  return 1;
 }
 MlPrometheusHull *h=ml_prometheus_track(entity,d.resource);
 if(h && h->unit && h->unit!=unit)return 1;
 const int complete=ml_prometheus_explode(mod,h,point);
 if(h && complete && h->blast_accepted){
  h->unit=unit;
  h->meltdown=1;
 }
 return complete;
}
/* Preserve charges and cooldown across local pilot changes and frame switches
 * within this mission. Native weapon magazines already live on their entities. */
static struct { MlSmokeUtility smoke;float tick; } ml_smoke_sessions[64];
static void ml_smoke_sessions_reset(void){
 __builtin_memset(ml_smoke_sessions,0,sizeof ml_smoke_sessions);
}
static void ml_smoke_switch(uint32_t entity,uint32_t unit,uint32_t capacity){
 if(g_smoke.entity==entity && g_smoke.unit==unit)return;
 unsigned prev_down=g_smoke.prev_down;
 if(g_smoke.entity){
  unsigned i=g_smoke.entity%64;
  ml_smoke_abort(&g_smoke);
  ml_smoke_sessions[i].smoke=g_smoke;
  ml_smoke_sessions[i].tick=ml_coop_clock;
 }
 ml_smoke_reset(&g_smoke);
 if(entity){
  unsigned i=entity%64;
  MlSmokeUtility *saved=&ml_smoke_sessions[i].smoke;
  if(saved->entity==entity && saved->unit==unit){
   g_smoke=*saved;
   g_smoke.cooldown-=ml_coop_clock-ml_smoke_sessions[i].tick;
   if(g_smoke.cooldown<0.f)g_smoke.cooldown=0.f;
  }else ml_smoke_bind(&g_smoke,entity,unit,capacity);
 }
 g_smoke.prev_down=prev_down;
}

static void ml_smoke_fire(HfMod *mod,MlSmokeUtility *smoke,const MlSnapshot *s){
 const HfApi *a=HF_API(mod);
  int available=a->version>=11&&a->size>=offsetof(HfApi,spawn_explosion)+sizeof(void*)&&a->spawn_explosion;
  if(!available||(!smoke->anchor_valid&&(!s||!s->unit))){
   a->log(mod,"EXOLAB SMOKE: burst REFUSED; missing unit or spawn_explosion");
   ml_smoke_refuse(smoke);
  }else{
   if(!smoke->anchor_valid){
    float root[3]={0},forward[2]={0};
    int basis=ml_smoke_get_basis(mod,s->unit,root,forward);
    if(!basis){
     a->log(mod,"EXOLAB SMOKE: burst REFUSED; root node position unavailable");
     ml_smoke_refuse(smoke);
    }else{
     ml_smoke_anchor(smoke,root,forward);
     const float reach=ml_runtime_passives(s->entity,s->unit).auxiliary_mul;
     smoke->model_pattern=ml_spread_salvo(mod,s->entity,s->unit,5.8f*reach,
                                         root[2]+1.5f,smoke->spread_points);
     a->log(mod,"EXOLAB SMOKE: fan basis=%s root=(%.1f,%.1f,%.1f) forward=(%.2f,%.2f)",
       smoke->model_pattern?"launcher_tubes":basis==1?"weapon_mounts":"root_fallback",(double)root[0],(double)root[1],(double)root[2],
       (double)forward[0],(double)forward[1]);
    }
   }
   if(smoke->active && smoke->anchor_valid){
    uint32_t shot=smoke->burst_index+1u;
    float position[3]={0};
    ml_smoke_burst_position(smoke,smoke->burst_index,position);
    float reach=ml_runtime_passives(s->entity,s->unit).auxiliary_mul;
    if(!smoke->model_pattern)
     for(int i=0;i<2;i++)position[i]=smoke->origin[i]+(position[i]-smoke->origin[i])*reach;
  int outcome=ml_coop_effect_explode(mod,HF_EXPLOSION_G3_SMOKE_DETONATION,position);
    if(outcome==HF_ACT_WAITING){
     if(smoke->pending_age<.02f)a->log(mod,"EXOLAB SMOKE: waiting for G-3 effect package, burst=%u/4",shot);
     ml_smoke_wait(smoke);
    }else if(outcome==HF_ACT_DONE||outcome==HF_ACT_REQUESTED||outcome==HF_ACT_QUEUED){
     ml_smoke_accept(smoke);
     if(shot==1){
      smoke->cooldown*=ml_runtime_utility_cooldown(s->entity,s->unit);
      ml_coop_entity_event(mod,"auxiliary_activated",s->entity,"pilot","smoke salvo");
     }
     a->log(mod,"EXOLAB SMOKE: burst ACK=%d shot=%u/4 unit=%u salvos_left=%u position=(%.1f,%.1f,%.1f)",
       outcome,shot,s->unit,smoke->charges,(double)position[0],(double)position[1],(double)position[2]);
     if(shot==ML_SMOKE_BURST_COUNT)a->log(mod,"EXOLAB SMOKE: fan COMPLETE unit=%u cooldown=%.1fs",s->unit,(double)smoke->cooldown);
    }else{
     a->log(mod,"EXOLAB SMOKE: burst REFUSED shot=%u/4 result=%d detail=%s",shot,outcome,
       a->last_log?a->last_log(mod):"unknown");
     ml_smoke_refuse(smoke);
    }
   }
  }
}

static void ml_smoke_tick(HfMod*mod,float dt,int piloting,const MlSnapshot*s,int menu_blocked){
 const HfApi*a=HF_API(mod);
 const MlProfile *profile=piloting && ml_coop_last_pilot.entity==s->entity?
                           ml_coop_chassis_profile(ml_coop_last_pilot.resource):NULL;
 int equipped=ml_smoke_selected(profile);
 int down=exolab_binding_down(equipped==1?ML_BIND_SUPPORT:ML_BIND_AUXILIARY);
 ml_smoke_switch(equipped?s->entity:0,equipped?s->unit:0,
                ml_utility_reserve(ML_SMOKE_AMMO,ml_native_profile_passives(profile).utility_ammo_mul));
 int host_only=ml_coop_role==HF_SESSION_JOINER;
 int allowed=equipped&&!menu_blocked;
 int attempt=0;
 if(host_only){
  if(allowed && down && !g_smoke.prev_down)
   ml_coop_utility_send(mod,ML_COOP_SMOKE,ml_coop_last_pilot.network,NULL);
  g_smoke.prev_down=down;
  if(g_smoke.cooldown>0.f && dt>0.f && dt<=.3f){
   g_smoke.cooldown-=dt;
   if(g_smoke.cooldown<0.f)g_smoke.cooldown=0.f;
  }
 }else attempt=ml_smoke_step(&g_smoke,s?s->entity:0,s?s->unit:0,equipped,allowed,down,dt);
 if((s?s->unit:0)!=g_smoke_last_selected_unit || (uint32_t)equipped!=g_smoke_last_selected_equipped){
  g_smoke_last_selected_unit=s?s->unit:0;g_smoke_last_selected_equipped=(uint32_t)equipped;
  if(s&&s->unit)a->log(mod,"EXOLAB SMOKE: pilot unit=%u entity=%u equipped=%d available=%d",s->unit,s->entity,equipped,g_smoke_unit_lookup!=0&&g_smoke_world_position!=0&&a->spawn_explosion!=0);
 }
 if(attempt)ml_smoke_fire(mod,&g_smoke,s);
 __atomic_store_n(&g_smoke_active,g_smoke.active,__ATOMIC_RELEASE);
 __atomic_store_n(&g_smoke_display,(uint32_t)equipped,__ATOMIC_RELEASE);
 __atomic_store_n(&g_smoke_charges,g_smoke.charges,__ATOMIC_RELEASE);
 __atomic_store_n(&g_smoke_maximum,g_smoke.maximum,__ATOMIC_RELEASE);
 __atomic_store_n(&g_smoke_cd_seconds,(uint32_t)(g_smoke.cooldown+.999f),__ATOMIC_RELEASE);
}

#endif

