#ifndef EXOLAB_TESLA_ORIGIN_H
#define EXOLAB_TESLA_ORIGIN_H

typedef struct MlTeslaShot {
 uint32_t weapon,unit,node;
 int resolve_arc,fired;
 _Alignas(16) float pose[16];
} MlTeslaShot;

static _Thread_local MlTeslaShot *ml_tesla_shot;
static HfFn_GenericFire ml_tesla_fire_next;
static HfFn_ArcWeaponUpdate ml_tesla_update_next;
static HfFn_ArcWeaponRecord ml_tesla_record_next;
static HfFn_UnitWorldPose ml_tesla_pose_next;
static HfFn_UnitNodeWorldPosition ml_tesla_position_next;
static HfFn_UnitHasNode ml_tesla_has_next;
static HfFn_UnitNode ml_tesla_node_next;
static uint32_t ml_tesla_socket,ml_tesla_corrections;
static float ml_tesla_engine_retry;
static int ml_tesla_engine_bound,ml_tesla_engine_wait_logged;
int exolab_rig_socket_info(HfMod*,uint32_t,uint32_t,uint32_t*,float[16]);

static int ml_tesla_capture(MlCombatOwner identity,MlTeslaShot *shot){
 if(!identity.unit || !identity.entity ||
    !ml_tesla_socket || ml_expansion_feed(identity.resource)!=MLA_TESLA_FEED)return 0;
 /* Read and validate the real barrel pose outside the override scope so a
    nested lookup can never capture a previously substituted transform. */
 MlTeslaShot *previous=ml_tesla_shot;
 ml_tesla_shot=NULL;
 uint32_t node=UINT32_MAX;
 const int found=exolab_rig_socket_info(g_mod,identity.unit,ml_tesla_socket,&node,shot->pose);
 ml_tesla_shot=previous;
 if(!found || node==UINT32_MAX || shot->pose[15]!=1.f)return 0;
 for(unsigned i=12;i<15;i++)
  if(!(shot->pose[i]>-100000.f && shot->pose[i]<100000.f))return 0;
 shot->weapon=identity.entity;
 shot->unit=identity.unit;
 shot->node=node;
 return 1;
}

static void ml_tesla_trace_origin(const MlTeslaShot *shot,const char *lookup){
 if(__atomic_fetch_add(&ml_tesla_corrections,1u,__ATOMIC_RELAXED)<12u)
  HF_API(g_mod)->log(g_mod,"EXOLAB TESLA: %s bound to barrel weapon=%u node=%u origin=%.2f,%.2f,%.2f",
                  lookup,shot->weapon,shot->node,shot->pose[12],shot->pose[13],shot->pose[14]);
}

static const float *ml_tesla_world_pose(uint32_t unit,int32_t node){
 const MlTeslaShot *shot=ml_tesla_shot;
 if(shot && shot->unit && (unit==shot->unit || unit==0 || unit==UINT32_MAX)){
  ml_tesla_trace_origin(shot,"world pose");
  return ml_tesla_pose_next(shot->unit,(int32_t)shot->node);
 }
 return ml_tesla_pose_next(unit,node);
}

static const float *ml_tesla_world_position(uint32_t unit,int32_t node){
 const MlTeslaShot *shot=ml_tesla_shot;
 if(shot && shot->unit && (unit==shot->unit || unit==0 || unit==UINT32_MAX)){
  ml_tesla_trace_origin(shot,"world position");
  return ml_tesla_position_next(shot->unit,(int32_t)shot->node);
 }
 return ml_tesla_position_next(unit,node);
}

static uint8_t ml_tesla_has_node(uint32_t unit,uint32_t name){
 if(ml_tesla_shot && ml_tesla_shot->unit && unit==ml_tesla_shot->unit)return 1;
 return ml_tesla_has_next(unit,name);
}

static uint32_t ml_tesla_unit_node(uint32_t unit,uint32_t name){
 const MlTeslaShot *shot=ml_tesla_shot;
 if(shot && shot->unit && unit==shot->unit){
  if(name!=ml_tesla_socket)ml_tesla_trace_origin(shot,"node lookup");
  return shot->node;
 }
 return ml_tesla_node_next(unit,name);
}

static void ml_tesla_generic_fire(uint64_t rcx,uint64_t unused,uint32_t weapon,uint64_t r9,uint32_t s5,
                                  uint32_t type,uint64_t s7,uint32_t s8,float s9,float s10,float s11,uint8_t s12){
 MlTeslaShot origin={0};
 MlTeslaShot *previous=ml_tesla_shot;
 MlCombatOwner identity;
 if(!previous || previous->weapon!=weapon){
  ml_tesla_shot=ml_combat_owner(g_mod,weapon,&identity) &&
   ml_tesla_capture(identity,&origin)?&origin:NULL;
 }
 ml_tesla_fire_next(rcx,unused,weapon,r9,s5,type,s7,s8,s9,s10,s11,s12);
 if(previous && previous->weapon==weapon)previous->fired=1;
 ml_tesla_shot=previous;
}

static void *ml_tesla_arc_record(void *descriptor){
 void *record=ml_tesla_record_next(descriptor);
 MlTeslaShot *shot=ml_tesla_shot;
 if(shot && shot->resolve_arc && !shot->unit && record && descriptor){
  MlCombatOwner identity;
  if(!HF_API(g_mod)->read((uintptr_t)descriptor,&identity,sizeof identity))
   ml_tesla_capture(identity,shot);
 }
 return record;
}

static void ml_tesla_arc_update(void *arcs,uint32_t index,float dt){
 MlTeslaShot origin={.resolve_arc=1};
 MlTeslaShot *previous=ml_tesla_shot;
 ml_tesla_shot=&origin;
 ml_tesla_update_next(arcs,index,dt);
 ml_tesla_shot=previous;
}

static void ml_tesla_origin_tick(HfMod *mod,float dt){
 if(ml_tesla_engine_bound)return;
 if(dt>0.f && dt<=.5f)ml_tesla_engine_retry-=dt;
 if(ml_tesla_engine_retry>0.f)return;
 ml_tesla_engine_retry=.75f;
 const HfApi *api=HF_API(mod);
 size_t size=0;
 const uintptr_t exe=api->module_base("helldivers2.exe",&size);
 if(!exe || size!=60719104u || !api->hook_ex)return;
 /* Beta exposes these through the engine table even when its by-name hook
    registry does not. Use the same slot and address checks as the chin gun. */
 const uintptr_t table=exe+0x27c8f10u;
 const uintptr_t has=exolab_unit_entry(api,exe,size,table,0x6d0u,0x1fe590u);
 const uintptr_t node=exolab_unit_entry(api,exe,size,table,0x6d8u,0x1fe5e0u);
 const uintptr_t pose=exolab_unit_entry(api,exe,size,table,0x90u,0x1fd220u);
 if(!has || !node || !pose){
  if(!ml_tesla_engine_wait_logged){
   ml_tesla_engine_wait_logged=1;
   api->log(mod,"EXOLAB TESLA ORIGIN: waiting for populated Unit table");
  }
  return;
 }
 ml_tesla_engine_bound=1;
 int node_result=api->hook_ex(mod,node,(void*)ml_tesla_unit_node,(void**)&ml_tesla_node_next,0);
 int has_result=node_result==0?
  api->hook_ex(mod,has,(void*)ml_tesla_has_node,(void**)&ml_tesla_has_next,0):-1;
 int pose_result=api->hook_ex(mod,pose,(void*)ml_tesla_world_pose,(void**)&ml_tesla_pose_next,0);
 api->log(mod,"EXOLAB TESLA ORIGIN: verified Unit table has=%d node=%d pose=%d",
          has_result,node_result,pose_result);
}

static void ml_tesla_origin_init(HfMod *mod){
 const HfApi *api=HF_API(mod);
 ml_tesla_socket=(uint32_t)(api->resource_hash("attach_muzzle")>>32);
 int position=hf_hook_UnitNodeWorldPosition(mod,ml_tesla_world_position,&ml_tesla_position_next,0);
 int fire=hf_hook_GenericFire(mod,ml_tesla_generic_fire,&ml_tesla_fire_next,0);
 int record=hf_hook_ArcWeaponRecord(mod,ml_tesla_arc_record,&ml_tesla_record_next,0);
 int update=hf_hook_ArcWeaponUpdate(mod,ml_tesla_arc_update,&ml_tesla_update_next,0);
 api->log(mod,"EXOLAB TESLA ORIGIN: hooks position=%d fire=%d arc_record=%d arc_update=%d",
          position,fire,record,update);
}
#endif
