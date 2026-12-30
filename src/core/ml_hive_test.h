#ifndef EXOLAB_ML_HIVE_TEST_H
#define EXOLAB_ML_HIVE_TEST_H

extern int exolab_rig_socket_pose(HfMod*,uint32_t,uint32_t,float[16]);
typedef void (*MlHiveReleaseMotion)(HfMotionManager*,uint32_t,uint8_t,uint8_t);
static const float ml_hive_launch_speed=24.f;

typedef struct MlHiveSpawn {
 uint32_t authority,network;
 float pose[16];
 void *context;
 uint64_t reserved;
} MlHiveSpawn;
_Static_assert(offsetof(MlHiveSpawn,context)==0x48 && sizeof(MlHiveSpawn)==0x58,
               "HellForge RequestEntitySpawn layout");

static struct MlHiveTrial {
 uint32_t entity,unit;
 float age,point[3],velocity[3];
 float follow_at;
 int released;
 int moving;
} ml_hive_trial;

static void ml_hive_reset(void){
 __atomic_store_n(&ml_hive_active_entity,0,__ATOMIC_RELAXED);
 __atomic_store_n(&ml_hive_seen_abilities,0,__ATOMIC_RELAXED);
 ml_hive_trial=(struct MlHiveTrial){0};
}

static HfMotionManager *ml_hive_live_motion(HfMod *mod,uint32_t entity,uint32_t unit){
 HfMotionManager *motion=hf_global_MotionManager(mod);
 const HfApi *api=HF_API(mod);
 uint32_t index,count,owner,owner_unit,flags;
 uintptr_t descriptors,descriptor,records,positions,sources;
 if(unit && motion && exolab_component_index(api,(uintptr_t)motion+0x48a0u,entity,&index) &&
        !api->read((uintptr_t)&motion->count,&count,4) && index<count &&
        !api->read((uintptr_t)&motion->records,&records,8) && records &&
        !api->read((uintptr_t)&motion->positions,&positions,8) && positions &&
        !api->read((uintptr_t)&motion->sources,&sources,8) && sources &&
        !api->read((uintptr_t)&motion->descriptors,&descriptors,8) && descriptors &&
        !api->read(descriptors+8u*(uintptr_t)index,&descriptor,8) && descriptor &&
        !api->read(descriptor+8,&owner,4) && owner==entity &&
        !api->read(descriptor+0x0c,&owner_unit,4) && owner_unit==unit &&
        !api->read(descriptor+0x14,&flags,4) && (flags&1u))return motion;
 return NULL;
}

static MlHiveReleaseMotion ml_hive_motion_release_fn(HfMod *mod){
 /* The native 1227 caller passes MotionManager, the Seeker id and two
  * zero flags. Match the call site and callee bytes before using it. */
 const HfApi *api=HF_API(mod);
 const size_t caller_rva=0x42727e,callee_rva=0x5a2e80;
 static const uint8_t caller[]={0x45,0x33,0xc9,0x48,0x8b,0x0d,0xd0,0xf2,0xef,0x02,
                               0x45,0x33,0xc0,0x8b,0x50,0x08,0xe8,0xed,0xbb,0x17,0x00};
 static const uint8_t callee[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10,
                               0x48,0x89,0x74,0x24,0x18,0x48,0x89,0x7c,0x24,0x20};
 uint8_t current[sizeof caller];
 size_t size=0;
 uintptr_t base=api->module_base("game.dll",&size);
 if(!base || size<callee_rva+sizeof callee || api->read(base+caller_rva,current,sizeof caller))return NULL;
 for(unsigned i=0;i<sizeof caller;i++)if(current[i]!=caller[i])return NULL;
 if(api->read(base+callee_rva,current,sizeof callee))return NULL;
 for(unsigned i=0;i<sizeof callee;i++)if(current[i]!=callee[i])return NULL;
 return (MlHiveReleaseMotion)(base+callee_rva);
}

static void ml_hive_start_ability(HfMod *mod,uint32_t entity,uint32_t ability,float age){
 HfFn_StartAbility start=hf_fn_StartAbility(mod);
 HfAbilityManager *manager=hf_global_AbilityManager(mod);
 if(!start || !manager)return;
 uint64_t result=start(manager,entity,ability,1u,1.f,0,0);
 HF_API(mod)->log(mod,"EXOLAB HIVE TEST: entity=%u age=%.3f requested ability=%u result=%llx",
                  entity,age,ability,(unsigned long long)result);
}

static void ml_hive_tick(HfMod *mod,float dt){
 struct MlHiveTrial *trial=&ml_hive_trial;
 if(!trial->entity || !(dt>0.f && dt<=.3f))return;
 const HfApi *api=HF_API(mod);
 const uint32_t entity=trial->entity;
 MlCombatOwner id;
 if(ml_coop_role!=HF_SESSION_SOLO || api->game_state(mod)!=HF_STATE_MISSION ||
    !ml_combat_owner(mod,entity,&id) || id.resource!=HF_ENTITY_G50_SEEKER ||
    (trial->unit && id.unit!=trial->unit) || api->is_authority(mod,entity)!=1){
  api->log(mod,"EXOLAB HIVE TEST: entity=%u ended before the next scheduled step",entity);
  ml_hive_reset();
  return;
 }
 trial->age+=dt;
 if(!trial->unit)trial->unit=id.unit;

 /* Check real forward displacement because the stock G-50's traced Motion
  * velocity fields stayed at zero even while the unit was moving. */
 if(!trial->moving){
  float actual[3];
  if(id.unit && ml_smoke_read_node(mod,id.unit,0,actual)){
   const float dx=actual[0]-trial->point[0],dy=actual[1]-trial->point[1];
   if(dx*trial->velocity[0]+dy*trial->velocity[1]>.35f*ml_hive_launch_speed){
    trial->moving=1;
    api->log(mod,"EXOLAB HIVE TEST: entity=%u forward movement confirmed at %.3fs",entity,trial->age);
   }
  }
  if(!trial->moving && !trial->released && trial->age>=.45f){
   trial->released=1;
   HfMotionManager *motion=ml_hive_live_motion(mod,entity,id.unit);
   MlHiveReleaseMotion release=ml_hive_motion_release_fn(mod);
   HfFn_SetVelocity velocity=hf_fn_SetVelocity(mod);
   if(motion && release && velocity){
    release(motion,entity,0,0);
    velocity(NULL,entity,trial->velocity);
    api->log(mod,"EXOLAB HIVE TEST: entity=%u native motion release and velocity request at %.3fs",
             entity,trial->age);
   }else{
    api->log(mod,"EXOLAB HIVE TEST: entity=%u release refused motion=%d signature=%d velocity=%d",
             entity,motion!=NULL,release!=NULL,velocity!=NULL);
   }
  }
  if(!trial->moving && trial->age>=1.25f){
   HfFn_RemoveEntity remove=hf_fn_RemoveEntity(mod);
   HfEntityManager *world=hf_global_EntityManager(mod);
   const unsigned seen=__atomic_load_n(&ml_hive_seen_abilities,__ATOMIC_RELAXED);
   const int cleanup=remove && world && !seen;
   api->log(mod,"EXOLAB HIVE TEST: entity=%u stalled; timed calls skipped cleanup=%d",entity,cleanup);
   if(cleanup)remove(world,entity);
   ml_hive_reset();
   return;
  }
 }
 if(!trial->moving)return;
 const unsigned seen=__atomic_load_n(&ml_hive_seen_abilities,__ATOMIC_RELAXED);
 if(seen&2u){
  api->log(mod,"EXOLAB HIVE TEST: entity=%u native 1230 already observed",entity);
  ml_hive_reset();
  return;
 }
 if(trial->follow_at>0.f){
  if(trial->age<trial->follow_at)return;
  ml_hive_start_ability(mod,entity,1230u,trial->age);
  ml_hive_reset();
 }else{
  if(!(seen&1u))ml_hive_start_ability(mod,entity,1227u,trial->age);
  trial->follow_at=trial->age+.26f;
 }
}

static int ml_hive_origin(HfMod *mod,uint32_t chassis,uint32_t unit,float point[3],float forward[2]){
 uint32_t launcher=ml_equipment_support_model(chassis,unit);
 uint32_t node=(uint32_t)(HF_API(mod)->resource_hash("exolab_seeker_carousel_launch_point")>>32);
 _Alignas(16) float pose[16];
 int named=launcher && exolab_rig_socket_pose(mod,launcher,node,pose);
 if(!named && !exolab_rig_socket_pose(mod,unit,ML_SOCKET_RIGHT,pose))return 0;
 for(int i=0;i<3;i++){
  point[i]=pose[12+i];
  if(!named)point[i]+=-.8183373f*pose[4+i]+.4893639f*pose[8+i];
  if(!(point[i]>=-10000.f && point[i]<=10000.f))return 0;
 }
 float root[3];
 if(ml_smoke_get_basis(mod,unit,root,forward)!=1){
  float length2=pose[4]*pose[4]+pose[5]*pose[5];
  if(!(length2>.01f && length2<16.f))return 0;
  float scale=-1.f/__builtin_sqrtf(length2);
  forward[0]=pose[4]*scale;forward[1]=pose[5]*scale;
 }
 return named?1:2;
}

static int ml_hive_test_launch(HfMod *mod,uint32_t chassis,uint32_t unit){
 const HfApi *api=HF_API(mod);
 if(ml_hive_trial.entity || ml_coop_role!=HF_SESSION_SOLO || api->game_state(mod)!=HF_STATE_MISSION ||
    !api->build_id || !ml_equal(api->build_id(),"25480438") ||
    !api->is_authority || api->is_authority(mod,chassis)!=1)return 0;
 HfFn_RequestEntitySpawn request=hf_fn_RequestEntitySpawn(mod);
 HfFn_ThrowableTypeRecord throwable=hf_fn_ThrowableTypeRecord(mod);
 HfFn_StartAbility start=hf_fn_StartAbility(mod);
 HfAbilityManager *abilities=hf_global_AbilityManager(mod);
 const HfLoadoutPackage *package=hf_record(mod,HF_ENTITY_G50_SEEKER,HfLoadoutPackage);
 if(package && package->package && api->load_package &&
    api->load_package(mod,package->package)==HF_PACKAGE_LOADING){
  api->log(mod,"EXOLAB HIVE: stock Seeker package loading; retry");
  return 0;
 }
 if(!request || !start || !abilities || !hf_fn_SetVelocity(mod) || !ml_hive_motion_release_fn(mod) ||
    !throwable || !throwable(HF_ENTITY_G50_SEEKER)){
  api->log(mod,"EXOLAB HIVE: stock Seeker resource or native spawn services unavailable");
  return 0;
 }
 float point[3],forward[2];
 int origin=ml_hive_origin(mod,chassis,unit,point,forward);
 if(!origin){
  api->log(mod,"EXOLAB HIVE: launch pose unavailable mech=%u unit=%u",chassis,unit);
  return 0;
 }
 /* Request a local, authoritative stock entity. The request consumes its
  * spawn info synchronously, as it does for HellForge's transport spawn. */
 _Alignas(16) uint8_t context[0x8a0]={0};
 MlHiveSpawn spawn={.authority=1,.network=0x7fff,
  .pose={forward[1],-forward[0],0,0,forward[0],forward[1],0,0,0,0,1,0,
         point[0],point[1],point[2],1},
  .context=context};
 uint32_t entity=0;
 ml_hive_requesting_spawn=1;
 request(&entity,HF_ENTITY_G50_SEEKER,&spawn);
 ml_hive_requesting_spawn=0;
 if(!entity || entity==UINT32_MAX || ml_trace_resource(entity)!=HF_ENTITY_G50_SEEKER ||
    api->is_authority(mod,entity)!=1){
  api->log(mod,"EXOLAB HIVE: no authoritative G-50 from spawn request entity=%u",entity);
  return 0;
 }
 if(api->credit_to_player)api->credit_to_player(mod,entity);
 ml_hive_trial=(struct MlHiveTrial){.entity=entity,
  .point={point[0],point[1],point[2]},
  .velocity={ml_hive_launch_speed*forward[0],ml_hive_launch_speed*forward[1],3.f}};
 __atomic_store_n(&ml_hive_seen_abilities,0,__ATOMIC_RELAXED);
 __atomic_store_n(&ml_hive_active_entity,entity,__ATOMIC_RELAXED);
 api->log(mod,"EXOLAB HIVE TEST: spawned entity=%u origin=%s at (%.2f,%.2f,%.2f)",
          entity,origin==1?"launch_node":"shoulder_transform",
          (double)point[0],(double)point[1],(double)point[2]);
 return 1;
}

#endif
