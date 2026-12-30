/* EXOLab v0.13.21 native private M-103 autonomous turret + HUD telemetry.
 */
#ifndef EXOLAB_TURRET_RUNTIME_H
#define EXOLAB_TURRET_RUNTIME_H
#include "ml_auto_turret_rules.h"
#define ML_M103_PRIVATE_NAME "somethinglurks/exolab/utility/m103_auto_turret_private"
#define ML_TURRET_CAPACITY 750u
#define ML_TURRET_RPM 800.f
static const HfSet ml_turret_baseline[]={
 {HF_FIELD(WeaponMagazine,capacity),HF_U32(ML_TURRET_CAPACITY)},
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,0),HF_F32(ML_TURRET_RPM)},
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,1),HF_F32(ML_TURRET_RPM)},
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,2),HF_F32(ML_TURRET_RPM)},
 {0}
};
static const HfEntityDef ml_turret_defs[2]={
 {.size=sizeof(HfEntityDef),.name=ML_M103_PRIVATE_NAME,.base=ML_M103_GUN_UNIT,.set=ml_turret_baseline},
 {.size=sizeof(HfEntityDef),.name="somethinglurks/exolab/utility/m103_auto_turret_auxiliary",
  .base=ML_M103_GUN_UNIT,.set=ml_turret_baseline},
};
static uint64_t g_turret_private_entity,g_aux_turret_private_entity;
static uint32_t g_turret_ready,g_aux_turret_ready;
typedef struct MlTurretStatus {
 uint32_t capacity,show,rounds,valid;
} MlTurretStatus;
static MlTurretStatus g_turret_status[2];
typedef struct MlTurretEntity {
 uint64_t resource;
 uint32_t entity,unit,network,authority;
} MlTurretEntity;
typedef struct MlTurretGun {
 uint32_t entity,unit,network,placed_unit,placed_parent;
 float rearm_window,rearm_poll,shot_gap,board_reseat;
 int was_piloted;
 int saw_empty;
 uint32_t previous_rounds,burst_shots,pause_stage,cadence_logs;
 int32_t refill_rounds;
 int ammo_reported;
} MlTurretGun;
typedef struct MlTurretChassis {
 uint64_t resource;
 uint32_t entity,network,reported_sides;
 uint32_t support_hull_unit,support_weapon_unit,support_missing_reported;
 MlTurretGun guns[2];
} MlTurretChassis;
static MlTurretChassis ml_turret_chassis[64];

int exolab_component_index(const HfApi*,uintptr_t,uint32_t,uint32_t*);
#include "ml_player_deploy.h"

ML_EXPORT uint64_t exolab_auto_turret_resource(void){
 return __atomic_load_n(&g_turret_ready,__ATOMIC_ACQUIRE)?g_turret_private_entity:0;
}
ML_EXPORT uint64_t exolab_aux_turret_resource(void){
 return __atomic_load_n(&g_aux_turret_ready,__ATOMIC_ACQUIRE)?g_aux_turret_private_entity:0;
}
static void ml_turret_log_fire_modes(HfMod *mod,HfRef resource,const char *label){
 const HfWeaponData *weapon=hf_record(mod,resource,HfWeaponData);
 if(!weapon)return;
 const HfBehavior *behavior=hf_record(mod,resource,HfBehavior);
 HF_API(mod)->log(mod,"EXOLAB M103 CADENCE: %s behavior=%u fire_modes=%u/%u/%u burst_rounds=%u",
                 label,behavior?behavior->behavior_id:0u,
                 weapon->fire_modes[0],weapon->fire_modes[1],weapon->fire_modes[2],weapon->burst_rounds);
}
static void ml_turret_register(HfMod*mod){
 const HfApi *api=HF_API(mod);
 /* HellForge caches registered definitions by block identity. */
 g_turret_private_entity=api->register_entity(mod,&ml_turret_defs[0]);
 g_aux_turret_private_entity=api->register_entity(mod,&ml_turret_defs[1]);
}
static void ml_turret_entities_ready(HfMod*mod,HfEvent event,void*user){
 (void)event;(void)user;
 const HfApi *api=HF_API(mod);
 const HfWeaponMagazine *donor=hf_record(mod,ML_M103_GUN_UNIT,HfWeaponMagazine);
 const HfProjectileWeapon *donor_rate=hf_record(mod,ML_M103_GUN_UNIT,HfProjectileWeapon);
 if(g_turret_private_entity==g_aux_turret_private_entity){
  __atomic_store_n(&g_turret_ready,0u,__ATOMIC_RELEASE);
  __atomic_store_n(&g_aux_turret_ready,0u,__ATOMIC_RELEASE);
  api->log(mod,"EXOLAB AUTOTURRET: right and left definitions must have distinct resources");
  return;
 }
 ml_turret_log_fire_modes(mod,ML_M103_GUN_UNIT,"donor");
 for(int side=0;side<2;side++){
  HfRef entity=side?g_aux_turret_private_entity:g_turret_private_entity;
  uint32_t *ready=side?&g_aux_turret_ready:&g_turret_ready;
  const HfWeaponMagazine *record=entity?hf_record(mod,entity,HfWeaponMagazine):NULL;
  const HfProjectileWeapon *rate=entity?hf_record(mod,entity,HfProjectileWeapon):NULL;
  int valid=record && donor && record!=donor && record->capacity==ML_TURRET_CAPACITY &&
            rate && donor_rate && rate!=donor_rate && rate->fire_rate[0]==ML_TURRET_RPM &&
            rate->fire_rate[1]==ML_TURRET_RPM && rate->fire_rate[2]==ML_TURRET_RPM;
  __atomic_store_n(ready,valid,__ATOMIC_RELEASE);
  if(valid)ml_turret_log_fire_modes(mod,entity,side?"left":"right");
  api->log(mod,"EXOLAB AUTOTURRET: %s private=%016llx capacity=%u rate=%.0f ready=%d",
            side?"left":"right",(unsigned long long)entity,record?record->capacity:0,
            rate?(double)rate->fire_rate[1]:0.0,valid);
 }
}
static uint8_t *ml_turret_describe(HfMod *mod,HfFn_EntityDescriptor lookup,uint32_t entity,MlTurretEntity *out){
 uint8_t *descriptor=entity && entity!=UINT32_MAX && lookup?lookup(entity):NULL;
 if(!descriptor || HF_API(mod)->read((uintptr_t)descriptor,out,sizeof *out) ||
    out->entity!=entity || !out->resource)return NULL;
 return descriptor;
}

static int ml_turret_is_chassis(HfRef resource){
 return exolab_chassis_frame(resource)!=0;
}
static void ml_turret_track_chassis(uint32_t entity,HfRef resource,uint32_t network){
 MlTurretChassis *free_slot=NULL;
 for(unsigned i=0;i<sizeof ml_turret_chassis/sizeof *ml_turret_chassis;i++){
  MlTurretChassis *parent=&ml_turret_chassis[i];
  if(parent->entity==entity && parent->resource==resource && parent->network==network)return;
  if(!parent->entity && !free_slot)free_slot=parent;
 }
 if(free_slot)*free_slot=(MlTurretChassis){.entity=entity,.resource=resource,.network=network};
}
static void ml_turret_spawn(HfMod*mod,const HfSpawnEvent*event,void*user){
 (void)mod;(void)user;
 if(event && event->entity && event->entity!=UINT32_MAX && ml_turret_is_chassis(event->resource))
  ml_turret_track_chassis(event->entity,event->resource,event->network);
}
static int ml_turret_mount_children(HfMod *mod,uint32_t chassis,uint32_t children[5]){
 const HfApi *api=HF_API(mod);
 HfMountManager *manager=hf_global_MountManager(mod);
 uintptr_t rows=0;
 uint32_t index=0;
 return manager && exolab_component_index(api,(uintptr_t)manager+0x20,chassis,&index) &&
        !api->read((uintptr_t)&manager->records,&rows,sizeof rows) && rows &&
        !api->read(rows+24ull*index,children,5*sizeof *children);
}

int exolab_rig_place_turret(HfMod*,uint32_t,uint32_t,uint32_t);

/* Verified on the M-103's live record in the v0.13.53 trace. */
#define ML_M103_BEHAVIOUR 212u
#define ML_M103_LOADED_STAGE 2u
#define ML_M103_EMPTY_STAGE 12u
#define ML_M103_REFILLED_STAGE 15u

static uintptr_t ml_turret_behaviour(HfMod*mod,uint32_t entity,uint32_t*stage){
 const HfApi*a=HF_API(mod);
 HfBehaviourManager*m=hf_global_BehaviourManager(mod);
 uintptr_t records=0,handles=0,handle=0;
 uint32_t index=0,handle_entity=0,record_id=0;
 if(!m||!exolab_component_index(a,(uintptr_t)m+0x40,entity,&index)||
    a->read((uintptr_t)&m->records,&records,sizeof records)||!records||
    a->read((uintptr_t)&m->handles,&handles,sizeof handles)||!handles||
    a->read(handles+sizeof(handle)*index,&handle,sizeof handle)||!handle||
    a->read(handle+8,&handle_entity,sizeof handle_entity)||handle_entity!=entity)return 0;
 uintptr_t record=records+0x1f8ull*index;
 if(a->read(record,&record_id,sizeof record_id)||record_id!=ML_M103_BEHAVIOUR||
    a->read(record+8,stage,sizeof *stage))return 0;
 return record+8;
}

/* At 800 RPM shots are 75 ms apart. Record the first few longer gaps
 * between actual ammo decrements and sample the AI stages around each gap. */
static void ml_turret_trace_cadence(HfMod *mod,MlTurretGun *gun,unsigned side,
                                    uint32_t rounds,float dt){
 if(gun->cadence_logs>=4)return;
 uint32_t previous=gun->previous_rounds;
 gun->previous_rounds=rounds;
 if(!previous || rounds>previous || !(dt>0.f && dt<=.25f)){
  gun->burst_shots=0;
  gun->shot_gap=0.f;
  gun->pause_stage=0;
  return;
 }
 if(gun->burst_shots && gun->shot_gap<60.f){
  float before=gun->shot_gap;
  gun->shot_gap+=dt;
  if(before<.24f && gun->shot_gap>=.24f)
   ml_turret_behaviour(mod,gun->entity,&gun->pause_stage);
 }
 if(rounds==previous)return;
 if(gun->burst_shots && gun->shot_gap>=.24f){
  uint32_t resumed_stage=0;
  ml_turret_behaviour(mod,gun->entity,&resumed_stage);
  HF_API(mod)->log(mod,"EXOLAB M103 CADENCE: %s entity=%u shots=%u gap=%.3fs pause_stage=%u resumed_stage=%u ammo=%u->%u",
                  side?"left":"right",gun->entity,gun->burst_shots,(double)gun->shot_gap,
                  gun->pause_stage,resumed_stage,previous,rounds);
  gun->cadence_logs++;
  gun->burst_shots=0;
 }
 gun->burst_shots+=previous-rounds;
 gun->shot_gap=0.f;
 gun->pause_stage=0;
}

static int ml_turret_rearm(HfMod *mod,uint32_t entity,uint8_t *descriptor,int32_t rounds){
 const HfApi *api=HF_API(mod);
 uint32_t stage=0;
 uintptr_t state=ml_turret_behaviour(mod,entity,&stage);
 if(!state || rounds<=0)return 0;
 if(stage!=ML_M103_EMPTY_STAGE && stage!=ML_M103_REFILLED_STAGE)return 0;
 HfFn_BehaviourStage enter=hf_fn_BehaviourStage(mod);
 HfFn_BehaviourStageCount count=hf_fn_BehaviourStageCount(mod);
 if(!enter || !count || count(ML_M103_BEHAVIOUR)<stage)return 0;
 void *context[2]={descriptor,(void*)state};
 enter(context,ML_M103_BEHAVIOUR,ML_M103_LOADED_STAGE);
 api->log(mod,"EXOLAB AUTOTURRET REARM: entity=%u rounds=%d stage=%u -> %u",entity,rounds,stage,ML_M103_LOADED_STAGE);
 return 1;
}

/* The service rack reports a refill from zero, even between HUD samples. */
void exolab_turret_resupplied(HfMod *mod,uint32_t entity,int32_t rounds){
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(mod);
 MlTurretEntity identity;
 uint8_t *descriptor=ml_turret_describe(mod,lookup,entity,&identity);
 if(!descriptor || !(identity.authority&1u) ||
    (identity.resource!=exolab_auto_turret_resource() &&
     identity.resource!=exolab_aux_turret_resource()))return;
 int side=identity.resource==exolab_aux_turret_resource();
 for(unsigned i=0;i<sizeof ml_turret_chassis/sizeof *ml_turret_chassis;i++){
  MlTurretGun *gun=&ml_turret_chassis[i].guns[side];
  if(gun->entity==entity && gun->unit==identity.unit && gun->network==identity.network){
   gun->saw_empty=1;
   return;
  }
 }
 ml_turret_rearm(mod,entity,descriptor,rounds);
}

/* Stage 12 also occurs with a nearly full magazine. Only an observed
 * empty-to-loaded transition authorizes an AI restart. */
static void ml_turret_refill_tick(HfMod *mod,MlTurretGun *gun,uint8_t *descriptor,int32_t rounds,float dt){
 if(rounds==0){
  gun->saw_empty=1;
  gun->rearm_window=0.f;
  return;
 }
 if(gun->saw_empty){
  gun->saw_empty=0;
  gun->rearm_window=1.f;
  gun->rearm_poll=0.f;
  gun->refill_rounds=rounds;
 }
 if(gun->rearm_window<=0.f)return;
 if(rounds<gun->refill_rounds){
  gun->rearm_window=0.f; /* Firing resumed without intervention. */
  return;
 }
 gun->refill_rounds=rounds;
 gun->rearm_window-=dt;
 gun->rearm_poll-=dt;
 if(gun->rearm_poll>0.f)return;
 gun->rearm_poll=.1f;
 if(ml_turret_rearm(mod,gun->entity,descriptor,rounds))
  gun->rearm_window=0.f;
}

static void ml_turret_publish_ammo(MlTurretStatus *status,uint32_t capacity,uint32_t rounds){
 __atomic_store_n(&status->capacity,capacity,__ATOMIC_RELEASE);
 __atomic_store_n(&status->rounds,rounds,__ATOMIC_RELEASE);
 __atomic_store_n(&status->valid,1u,__ATOMIC_RELEASE);
}

static void ml_turret_runtime_tick(HfMod*mod,uint32_t piloted,const int expected[2],float dt){
 const HfApi *api=HF_API(mod);
 const HfRef resources[2]={exolab_auto_turret_resource(),exolab_aux_turret_resource()};
 for(unsigned side=0;side<2;side++){
  MlTurretStatus *status=&g_turret_status[side];
  __atomic_store_n(&status->show,piloted && expected[side],__ATOMIC_RELEASE);
  __atomic_store_n(&status->valid,0u,__ATOMIC_RELEASE);
 }
 if(!resources[0] && !resources[1])return;
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(mod);
 if(!lookup)return;
 MlTurretEntity pilot;
 if(ml_turret_describe(mod,lookup,piloted,&pilot) && ml_turret_is_chassis(pilot.resource))
  ml_turret_track_chassis(piloted,pilot.resource,pilot.network);

 HfFn_IsDead is_dead=hf_fn_IsDead(mod);
 HfHealthManager *health=hf_global_HealthManager(mod);
 HfFn_RemoveEntity remove=hf_fn_RemoveEntity(mod);
 HfEntityManager *entities=hf_global_EntityManager(mod);
 HfFn_MagazineRounds get=hf_fn_MagazineRounds(mod);
 HfFn_MagazineCapacity max=hf_fn_MagazineCapacity(mod);
 HfWeaponManager *weapons=hf_global_WeaponManager(mod);
 HfWeaponMagazines *magazines=hf_global_WeaponMagazines(mod);
 for(unsigned i=0;i<sizeof ml_turret_chassis/sizeof *ml_turret_chassis;i++){
  MlTurretChassis *parent=&ml_turret_chassis[i];
  if(!parent->entity)continue;
  MlTurretEntity chassis;
  int present=ml_turret_describe(mod,lookup,parent->entity,&chassis) &&
              chassis.resource==parent->resource && chassis.network==parent->network;
  int destroyed=!present || (health && is_dead && is_dead(health,parent->entity));
  uint32_t children[5];
  if(present && ml_turret_mount_children(mod,parent->entity,children)){
   for(unsigned slot=0;slot<5;slot++){
    MlTurretEntity child;
    if(!ml_turret_describe(mod,lookup,children[slot],&child))continue;
    int side=child.resource==resources[0]?0:child.resource==resources[1]?1:-1;
    if(side<0)continue;
    MlTurretGun *gun=&parent->guns[side];
    if(gun->entity!=child.entity || gun->unit!=child.unit || gun->network!=child.network)
     *gun=(MlTurretGun){.entity=child.entity,.unit=child.unit,.network=child.network};
   }
  }
  unsigned gun_count=0;
  for(unsigned side=0;side<2;side++){
   MlTurretGun *gun=&parent->guns[side];
   unsigned side_bit=1u<<side;
   MlTurretEntity child;
   uint8_t *descriptor=ml_turret_describe(mod,lookup,gun->entity,&child);
   if(!descriptor || child.resource!=resources[side] || child.unit!=gun->unit || child.network!=gun->network){
    if(present && !destroyed && piloted==parent->entity && expected[side] &&
       !(parent->reported_sides&side_bit)){
     parent->reported_sides|=side_bit;
     api->log(mod,"EXOLAB AUTOTURRET: %s mount child not found chassis=%u unit=%u",
              side?"left":"right",parent->entity,chassis.unit);
    }
    *gun=(MlTurretGun){0};
    continue;
   }
   gun_count++;
   if(destroyed){
    if(remove && entities && (child.authority&1u))remove(entities,gun->entity);
    continue;
   }
   const int show=parent->entity==piloted;
   if(show && !gun->was_piloted)gun->board_reseat=.28f;
   if(!show)gun->board_reseat=0.f;
   gun->was_piloted=show;
   const int needs_seat=child.unit!=gun->placed_unit || chassis.unit!=gun->placed_parent;
   const int needs_refresh=gun->board_reseat>0.f && dt>=gun->board_reseat;
   if(gun->board_reseat>dt)gun->board_reseat-=dt;
   if((needs_seat || needs_refresh) &&
      exolab_rig_place_turret(mod,chassis.unit,child.unit,side?ML_SOCKET_LEFT:ML_SOCKET_RIGHT)){
    gun->placed_unit=child.unit;
    gun->placed_parent=chassis.unit;
    if(needs_refresh)gun->board_reseat=0.f;
    api->log(mod,"EXOLAB AUTOTURRET: %s gun entity=%u %s on chassis=%u",
              side?"left":"right",child.entity,needs_refresh?"refreshed after boarding":"seated",parent->entity);
   }
   if(child.unit && needs_seat && (child.unit!=gun->placed_unit || chassis.unit!=gun->placed_parent) && show &&
      !(parent->reported_sides&side_bit)){
    parent->reported_sides|=side_bit;
    api->log(mod,"EXOLAB AUTOTURRET: %s child=%u unit=%u waiting for shoulder link chassis=%u unit=%u",
             side?"left":"right",child.entity,child.unit,parent->entity,chassis.unit);
   }
   MlTurretStatus *status=&g_turret_status[side];
   if(show)__atomic_store_n(&status->show,1u,__ATOMIC_RELEASE);
   uint32_t index;
   if(!get || !max || !weapons || !magazines ||
      !exolab_component_index(api,(uintptr_t)&magazines->hash,gun->entity,&index))continue;
   int32_t capacity=max(NULL,gun->entity),rounds=get(weapons,gun->entity);
   if(capacity<=0 || capacity>2047 || rounds<0 || rounds>capacity+1)continue;
   if(show && !gun->ammo_reported){
    gun->ammo_reported=1;
    api->log(mod,"EXOLAB AUTOTURRET: %s gun entity=%u unit=%u ammo=%d/%d",
             side?"left":"right",child.entity,child.unit,rounds,capacity);
   }
   if(child.authority&1u){
    ml_turret_trace_cadence(mod,gun,side,(uint32_t)rounds,dt);
    ml_turret_refill_tick(mod,gun,descriptor,rounds,dt);
   }else{
    gun->saw_empty=0;
    gun->rearm_window=0.f;
   }
   if(show)ml_turret_publish_ammo(status,capacity,rounds);
  }
  if(destroyed && !gun_count)*parent=(MlTurretChassis){0};
 }
}

static void ml_turret_runtime_reset(void){
 for(unsigned side=0;side<2;side++){
  __atomic_store_n(&g_turret_status[side].show,0u,__ATOMIC_RELEASE);
  __atomic_store_n(&g_turret_status[side].valid,0u,__ATOMIC_RELEASE);
 }
 for(unsigned i=0;i<sizeof ml_turret_chassis/sizeof *ml_turret_chassis;i++)
  ml_turret_chassis[i]=(MlTurretChassis){0};
}
#endif
