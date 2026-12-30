#ifndef EXOLAB_ML_PLASMA_RECHARGE_H
#define EXOLAB_ML_PLASMA_RECHARGE_H

#include "ml_plasma_recharge_rules.h"
#define ML_PLASMA_START "somethinglurks_exolab_plasma_recharge_start"
#define ML_PLASMA_LOOP "somethinglurks_exolab_plasma_recharge_loop"
#define ML_PLASMA_STOP "somethinglurks_exolab_plasma_recharge_stop"
#define ML_PLASMA_FALLBACK_START "somethinglurks_exolab_plasma_recharge"
#define ML_PLASMA_START_SECONDS 2.2201875f
#define ML_PLASMA_LOOP_SECONDS (50427.f/48000.f)

typedef struct MlPlasmaArm {
 uint32_t entity,unit,hull,hull_entity,voice,emitter,event;
 int rounds,authority,charging;
 int logged_unpiloted;
 float until_charge,replica_charge_timeout,audio_remaining;
} MlPlasmaArm;
/* Two arms per tracked hull, plus a fallback for the currently boarded hull. */
static MlPlasmaArm ml_plasma_arms[65][2];

enum { ML_PLASMA_BANK_SPLIT=1, ML_PLASMA_BANK_FALLBACK=2 };

static int ml_plasma_load_bank(HfMod *mod,const char *name){
 static _Alignas(16) char bytes[2*1024*1024];
 char path[ML_PATH];
 ml_copy(path,sizeof path,g_sfx_root);
 ml_cat(path,sizeof path,name);
 const int size=ml_read_file(path,bytes,sizeof bytes);
 uint32_t bank=0;
 const int result=size>=8 && bytes[0]=='B' && bytes[1]=='K' && bytes[2]=='H' && bytes[3]=='D'?
       ml_horn_load_bank(bytes,(uint32_t)size,&bank):0;
 HF_API(mod)->log(mod,"EXOLAB PLASMA: positional bank %s id=%u result=%d bytes=%d",name,bank,result,size);
 return result==1;
}

static int ml_plasma_bank(HfMod *mod,float dt){
 static int attempted,mode;
 if(attempted)return mode;
 if(!ml_warhorn_prepare(mod,dt) || !ml_horn_load_bank || !g_sfx_root[0])return 0;
 attempted=1;
 if(ml_plasma_load_bank(mod,"exolab_plasma_recharge.bnk"))mode=ML_PLASMA_BANK_SPLIT;
 else if(ml_plasma_load_bank(mod,"exolab_plasma_recharge_fallback.bnk"))mode=ML_PLASMA_BANK_FALLBACK;
 return mode;
}

static uint32_t ml_plasma_post(HfMod *mod,const MlPlasmaArm *arm,uint32_t event,uint32_t *emitter){
 uint32_t voice=ml_audio_post(mod,arm->unit,event,ML_HORN_ROOT,0,emitter);
 if(!voice)voice=ml_audio_post(mod,arm->hull,event,ML_HORN_ROOT,0,emitter);
 return voice;
}

static void ml_plasma_sound(HfMod *mod,MlPlasmaArm *arm,int charging,int live,float dt){
 if(charging){
  const int bank=ml_plasma_bank(mod,dt);
  if(!arm->charging){
   arm->charging=1;
   arm->event=hf_wwise_id(bank==ML_PLASMA_BANK_FALLBACK?ML_PLASMA_FALLBACK_START:ML_PLASMA_START);
   arm->emitter=UINT32_MAX;
   if(bank)
    arm->voice=ml_plasma_post(mod,arm,arm->event,&arm->emitter);
   arm->audio_remaining=ML_PLASMA_START_SECONDS;
  }else if(bank==ML_PLASMA_BANK_SPLIT && (arm->audio_remaining-=dt)<=0.f){
   arm->event=hf_wwise_id(ML_PLASMA_LOOP);
   arm->emitter=UINT32_MAX;
   arm->voice=ml_plasma_post(mod,arm,arm->event,&arm->emitter);
   arm->audio_remaining+=arm->voice?ML_PLASMA_LOOP_SECONDS:.25f;
  }
  return;
 }
 if(!arm->charging)return;
 arm->charging=0;
 arm->audio_remaining=0.f;
 if(arm->voice){
  if(ml_horn_stop_playing)ml_horn_stop_playing(arm->voice,30,4);
  else if(ml_horn_event_action && arm->emitter!=UINT32_MAX)
   ml_horn_event_action(arm->event,0,arm->emitter,30,4,0);
  arm->voice=0;
 }
 if(live && ml_plasma_bank(mod,dt))ml_plasma_post(mod,arm,hf_wwise_id(ML_PLASMA_STOP),NULL);
}

static void ml_plasma_clear(HfMod *mod,MlPlasmaArm *arm){
 ml_plasma_sound(mod,arm,0,0,0.f);
 *arm=(MlPlasmaArm){0};
}

static int ml_plasma_replicated_rounds(HfMod *mod,uint32_t entity,const void *descriptor){
 const HfApi *api=HF_API(mod);
 const HfWeaponMagazines *magazines=hf_global_WeaponMagazines(mod);
 uintptr_t owners,live,owner;
 uint32_t index;
 int32_t rounds;
 if(!magazines || !exolab_component_index(api,(uintptr_t)&magazines->hash,entity,&index) ||
    api->read((uintptr_t)&magazines->descriptors,&owners,sizeof owners) || !owners ||
    api->read(owners+8ull*index,&owner,sizeof owner) || owner!=(uintptr_t)descriptor ||
    api->read((uintptr_t)&magazines->live,&live,sizeof live) || !live ||
    api->read(live+12ull*index+4,&rounds,sizeof rounds))return -1;
 return rounds;
}

static void ml_plasma_arm_tick(HfMod *mod,MlPlasmaArm *arm,uint32_t entity,uint32_t hull,
                               uint32_t gun,HfWeaponManager *weapons,MlSnapshot *fuel,int piloted,float dt){
 const HfApi *api=HF_API(mod);
 MlCombatOwner live;
 const void *owner=ml_combat_owner(mod,gun,&live);
 if(!owner || !live.unit || !ml_plasma_resource(live.resource)){
  if(arm->entity)ml_plasma_clear(mod,arm);
  return;
 }
 const int cap=ml_foundry_capacity(NULL,gun);
 int rounds=ml_foundry_rounds(weapons,gun);
 if(rounds<0)rounds=ml_plasma_replicated_rounds(mod,gun,owner);
 if(cap<=0 || cap>2047 || rounds<0 || rounds>cap){
  if(arm->entity)ml_plasma_clear(mod,arm);
  return;
 }
 const int authority=api->is_authority(mod,gun)==1;
 if(arm->entity!=gun || arm->unit!=live.unit || arm->hull!=hull || arm->hull_entity!=entity){
  ml_plasma_clear(mod,arm);
  *arm=(MlPlasmaArm){.entity=gun,.unit=live.unit,.hull=hull,.hull_entity=entity,.rounds=rounds,
                     .authority=authority,.until_charge=ML_PLASMA_DELAY};
  return;
 }
 const int before=arm->rounds;
 arm->rounds=rounds;
 if(rounds<before || authority!=arm->authority){
  arm->authority=authority;
  arm->until_charge=ML_PLASMA_DELAY;
  arm->replica_charge_timeout=0.f;
  ml_plasma_sound(mod,arm,0,1,dt);
  return;
 }
 if(!authority){
  if(rounds>before && rounds<cap)arm->replica_charge_timeout=1.75f;
  else if(rounds==cap || (arm->replica_charge_timeout-=dt)<=0.f)arm->replica_charge_timeout=0.f;
  ml_plasma_sound(mod,arm,arm->replica_charge_timeout>0.f,1,dt);
  return;
 }
 if(rounds==cap){
  arm->until_charge=ML_PLASMA_DELAY;
  ml_plasma_sound(mod,arm,0,1,dt);
  return;
 }

 if(!fuel){
  ml_plasma_sound(mod,arm,0,1,dt);
  return;
 }
 const int requested=ml_plasma_recharge_dose(&arm->until_charge,rounds,cap,dt);
 if(!requested){
  if(arm->charging)ml_plasma_sound(mod,arm,1,1,dt);
  return;
 }
 /* The reactor is bound to the hull, while the ammo write follows weapon authority. */
 ml_foundry_add(NULL,gun,requested);
 const int after=ml_foundry_rounds(weapons,gun);
 if(after<=rounds || after>cap){
  ml_plasma_sound(mod,arm,0,1,dt);
  return;
 }
 const MlRuntimeApi *runtime=mechlab_get_api(ML_RUNTIME_ABI);
 const float spent=ml_plasma_fuel_charge(after-rounds,fuel->fuel,fuel->fuel_use_mul);
 if(spent>0.f)runtime->adjust(fuel->entity,fuel->unit,0.f,-spent);
 runtime->get_snapshot(fuel->entity,fuel->unit,fuel);
 arm->rounds=after;
 if(!piloted && !arm->logged_unpiloted){
  arm->logged_unpiloted=1;
  api->log(mod,"EXOLAB PLASMA: background recharge hull=%u weapon=%u rounds=%d/%d",entity,gun,after,cap);
 }
 if(after==cap){
  arm->until_charge=ML_PLASMA_DELAY;
  if(arm->charging)ml_plasma_sound(mod,arm,0,1,dt);
  else {
   const int bank=ml_plasma_bank(mod,dt);
   if(bank)ml_plasma_post(mod,arm,hf_wwise_id(bank==ML_PLASMA_BANK_FALLBACK?ML_PLASMA_FALLBACK_START:ML_PLASMA_START),NULL);
  }
 }else{
  ml_plasma_sound(mod,arm,1,1,dt);
 }
}

static void ml_plasma_hull_tick(HfMod *mod,uint32_t entity,uint32_t unit,HfWeaponManager *weapons,
                               MlSnapshot *fuel,int piloted,unsigned index,float dt){
 uint32_t children[5]={0};
 if(entity && unit)ml_turret_mount_children(mod,entity,children);
 int charging=0;
 for(unsigned side=0;side<2;side++){
  MlPlasmaArm *arm=&ml_plasma_arms[index][side];
  if(arm->hull_entity && (arm->hull_entity!=entity || arm->hull!=unit)){
   ml_runtime_plasma_fuel_lock(arm->hull_entity,arm->hull,0);
   ml_plasma_clear(mod,arm);
  }
  if(children[side] || arm->entity)
   ml_plasma_arm_tick(mod,arm,entity,unit,children[side],weapons,fuel,piloted,dt);
  charging|=arm->authority && arm->charging;
 }
 if(fuel)ml_runtime_plasma_fuel_lock(entity,unit,charging && fuel->fuel<=0.f);
}

static void ml_plasma_tick(HfMod *mod,uint32_t state,MlSnapshot *pilot,int piloting,float dt){
 const int world=state==HF_STATE_MISSION || (state==HF_STATE_SHIP && piloting);
 HfWeaponManager *weapons=world?hf_global_WeaponManager(mod):NULL;
 if(!weapons || !ml_foundry_rounds || !ml_foundry_capacity || !ml_foundry_add || !HF_API(mod)->is_authority){
  ml_runtime_plasma_fuel_lock(pilot->entity,pilot->unit,0);
  for(unsigned i=0;i<65;i++)
   for(unsigned side=0;side<2;side++)
    if(ml_plasma_arms[i][side].entity){
     MlPlasmaArm *arm=&ml_plasma_arms[i][side];
     ml_runtime_plasma_fuel_lock(arm->hull_entity,arm->hull,0);
     ml_plasma_clear(mod,arm);
    }
  return;
 }
 if(!(dt>0.f && dt<=.3f))return;
 int tracked_pilot=0;
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(mod);
 HfHealthManager *health=hf_global_HealthManager(mod);
 HfFn_IsDead dead=hf_fn_IsDead(mod);
 const MlRuntimeApi *runtime=mechlab_get_api(ML_RUNTIME_ABI);
 for(unsigned i=0;i<64;i++){
  const MlTurretChassis *tracked=&ml_turret_chassis[i];
  MlTurretEntity hull;
  const int live=tracked->entity && ml_turret_describe(mod,lookup,tracked->entity,&hull) &&
   hull.resource==tracked->resource && hull.network==tracked->network && (!health || !dead || !dead(health,hull.entity));
  const int local=live && piloting && hull.entity==pilot->entity && hull.unit==pilot->unit;
  MlSnapshot parked={.size=sizeof parked};
  MlSnapshot *fuel=local?pilot:NULL;
  if(live && !local && runtime->get_snapshot(hull.entity,hull.unit,&parked))fuel=&parked;
  if(local)tracked_pilot=1;
  ml_plasma_hull_tick(mod,live?hull.entity:0,live?hull.unit:0,weapons,fuel,local,i,dt);
 }
 if(piloting && !tracked_pilot)
  ml_plasma_hull_tick(mod,pilot->entity,pilot->unit,weapons,pilot,1,64,dt);
 else ml_plasma_hull_tick(mod,0,0,weapons,NULL,0,64,dt);
}
#endif
