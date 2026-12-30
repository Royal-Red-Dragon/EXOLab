#ifndef EXOLAB_TESLA_MUZZLE_TRIAL_H
#define EXOLAB_TESLA_MUZZLE_TRIAL_H

/* Keep native lookups for valid nodes. Recover the muzzle only during
   a native Tesla update after pilot input, or an actual fire call. */
typedef struct MlTeslaMuzzleScope {
 uint32_t unit;
 int arc_update;
} MlTeslaMuzzleScope;

static _Thread_local MlTeslaMuzzleScope ml_tesla_muzzle_scope;
static HfFn_ArcWeaponUpdate ml_tesla_arc_update_next;
static HfFn_ArcWeaponRecord ml_tesla_arc_record_next;
static HfFn_UnitHasNode ml_tesla_has_node_next;
static HfFn_UnitNode ml_tesla_node_next;
static HfFn_UnitWorldPose ml_tesla_pose_next;
static HfFn_UnitNodeWorldPosition ml_tesla_position_next;
static int ml_tesla_muzzle_active(uint32_t weapon,uint32_t unit);
static uint32_t ml_tesla_socket_alias,ml_tesla_muzzle_node,ml_tesla_muzzle_reports;
static float ml_tesla_muzzle_retry;
static int ml_tesla_muzzle_attempted;
uintptr_t exolab_unit_entry(const HfApi*,uintptr_t,size_t,uintptr_t,unsigned,unsigned);

static uint32_t ml_tesla_resolve_muzzle(uint32_t unit){
 if(!unit || !ml_tesla_has_node_next || !ml_tesla_node_next ||
    !ml_tesla_has_node_next(unit,ml_tesla_muzzle_node))return UINT32_MAX;
 return ml_tesla_node_next(unit,ml_tesla_muzzle_node);
}

static void ml_tesla_muzzle_report(const char *lookup,uint32_t unit,int32_t node){
 if(__atomic_fetch_add(&ml_tesla_muzzle_reports,1u,__ATOMIC_RELAXED)<12u)
  HF_API(g_mod)->log(g_mod,"EXOLAB TESLA MUZZLE TRIAL: %s -> muzzle unit=%u node=%d",lookup,unit,node);
}

static uint8_t ml_tesla_has_node_trial(uint32_t unit,uint32_t name){
 const uint8_t found=ml_tesla_has_node_next(unit,name);
 if(found || !unit || unit!=ml_tesla_muzzle_scope.unit)return found;
 return ml_tesla_resolve_muzzle(unit)!=UINT32_MAX;
}

static uint32_t ml_tesla_unit_node_trial(uint32_t unit,uint32_t name){
 const uint32_t original=ml_tesla_node_next(unit,name);
 if(!unit || unit!=ml_tesla_muzzle_scope.unit ||
    (original!=UINT32_MAX && name!=ml_tesla_socket_alias))return original;
 const uint32_t muzzle=ml_tesla_resolve_muzzle(unit);
 if(muzzle==UINT32_MAX)return original;
 ml_tesla_muzzle_report(original==UINT32_MAX?"missing socket":"attach_muzzle",unit,(int32_t)muzzle);
 return muzzle;
}

static int ml_tesla_origin_missing(const float *position){
 float xyz[3];
 return !position || (!HF_API(g_mod)->read((uintptr_t)position,xyz,sizeof xyz) &&
  xyz[0]==0.f && xyz[1]==0.f && xyz[2]==0.f);
}

static const float *ml_tesla_muzzle_origin(uint32_t unit,int32_t node,int world_pose){
 const uint32_t weapon_unit=ml_tesla_muzzle_scope.unit;
 const int scoped=weapon_unit && (unit==weapon_unit || !unit || unit==UINT32_MAX);
 const int invalid_unit=!unit || unit==UINT32_MAX;
 const uint32_t muzzle=scoped?ml_tesla_resolve_muzzle(weapon_unit):UINT32_MAX;
 if(muzzle!=UINT32_MAX && (invalid_unit || node<0)){
  ml_tesla_muzzle_report(world_pose?"missing unit/pose node":"missing unit/position node",
                         weapon_unit,(int32_t)muzzle);
  return world_pose?ml_tesla_pose_next(weapon_unit,(int32_t)muzzle):
                    ml_tesla_position_next(weapon_unit,(int32_t)muzzle);
 }
 const float *original=world_pose?ml_tesla_pose_next(unit,node):ml_tesla_position_next(unit,node);
 if(muzzle==UINT32_MAX || !ml_tesla_origin_missing(original?(world_pose?original+12:original):NULL))
  return original;
 ml_tesla_muzzle_report(world_pose?"zero world pose":"zero world position",weapon_unit,(int32_t)muzzle);
 return world_pose?ml_tesla_pose_next(weapon_unit,(int32_t)muzzle):
                   ml_tesla_position_next(weapon_unit,(int32_t)muzzle);
}

static const float *ml_tesla_world_pose_trial(uint32_t unit,int32_t node){
 return ml_tesla_muzzle_origin(unit,node,1);
}

static const float *ml_tesla_world_position_trial(uint32_t unit,int32_t node){
 return ml_tesla_muzzle_origin(unit,node,0);
}

static void *ml_tesla_arc_record_trial(void *descriptor){
 void *record=ml_tesla_arc_record_next(descriptor);
 if(ml_tesla_muzzle_scope.arc_update){
  MlCombatOwner owner;
  ml_tesla_muzzle_scope.unit=0;
  if(record && descriptor && !HF_API(g_mod)->read((uintptr_t)descriptor,&owner,sizeof owner) &&
     owner.entity && ml_expansion_feed(owner.resource)==MLA_TESLA_FEED &&
     ml_tesla_muzzle_active(owner.entity,owner.unit))
   ml_tesla_muzzle_scope.unit=owner.unit;
 }
 return record;
}

static void ml_tesla_arc_update_trial(void *arcs,uint32_t index,float dt){
 const MlTeslaMuzzleScope outer=ml_tesla_muzzle_scope;
 ml_tesla_muzzle_scope=(MlTeslaMuzzleScope){.arc_update=1};
 ml_tesla_arc_update_next(arcs,index,dt);
 ml_tesla_muzzle_scope=outer;
}

static void ml_tesla_muzzle_trial_tick(HfMod *mod,float dt){
 if(ml_tesla_muzzle_attempted)return;
 if(dt>0.f && dt<=.5f)ml_tesla_muzzle_retry-=dt;
 if(ml_tesla_muzzle_retry>0.f)return;
 ml_tesla_muzzle_retry=.75f;
 const HfApi *api=HF_API(mod);
 size_t size=0;
 const uintptr_t exe=api->module_base("helldivers2.exe",&size);
 if(!exe || size!=60719104u || !api->hook_ex)return;
 /* Use the same verified Unit table slots as the earlier muzzle resolver. */
 const uintptr_t table=exe+0x27c8f10u;
 const uintptr_t has=exolab_unit_entry(api,exe,size,table,0x6d0u,0x1fe590u);
 const uintptr_t node=exolab_unit_entry(api,exe,size,table,0x6d8u,0x1fe5e0u);
 const uintptr_t pose=exolab_unit_entry(api,exe,size,table,0x90u,0x1fd220u);
 if(!has || !node || !pose)return;
 ml_tesla_muzzle_attempted=1;
 const int node_result=api->hook_ex(mod,node,(void*)ml_tesla_unit_node_trial,(void**)&ml_tesla_node_next,0);
 const int has_result=node_result==0?api->hook_ex(mod,has,(void*)ml_tesla_has_node_trial,
                                                 (void**)&ml_tesla_has_node_next,0):-1;
 const int pose_result=api->hook_ex(mod,pose,(void*)ml_tesla_world_pose_trial,
                                      (void**)&ml_tesla_pose_next,0);
 api->log(mod,"EXOLAB TESLA MUZZLE TRIAL: Unit table has=%d node=%d pose=%d",has_result,node_result,pose_result);
}

static void ml_tesla_muzzle_trial_init(HfMod *mod){
 const HfApi *api=HF_API(mod);
 ml_tesla_socket_alias=(uint32_t)(api->resource_hash("attach_muzzle")>>32);
 ml_tesla_muzzle_node=(uint32_t)(api->resource_hash("muzzle")>>32);
 const int record=hf_hook_ArcWeaponRecord(mod,ml_tesla_arc_record_trial,&ml_tesla_arc_record_next,0);
 const int update=hf_hook_ArcWeaponUpdate(mod,ml_tesla_arc_update_trial,&ml_tesla_arc_update_next,0);
 const int position=hf_hook_UnitNodeWorldPosition(mod,ml_tesla_world_position_trial,&ml_tesla_position_next,0);
 api->log(mod,"EXOLAB TESLA MUZZLE TRIAL: arc_record=%d arc_update=%d position=%d",record,update,position);
}

#endif
