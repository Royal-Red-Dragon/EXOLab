#ifndef ML_CLIMATE_MISSION_H
#define ML_CLIMATE_MISSION_H
#include "ml_climate_rules.h"

#define ML_CLIMATE_SHARE_KEY UINT64_C(0x4d4c434c494d4154)

static struct {
 MlClimate profile,candidate,shared;
 unsigned samples,active,logged_unknown,native_reports;
 float poll,elapsed;
} ml_climate_mission;
static uint32_t ml_climate_hud_profile;

static int ml_climate_witness(const HfApi *api){
 size_t bytes=0;
 const uintptr_t dll=api->module_base("game.dll",&bytes);
 /* Build 25480438 loads the row pointer at +0x50, indexes it by 72
    and multiplies the weapon's cooling rate by the float at row +0. */
 return api->build_id && ml_equal(api->build_id(),"25480438") && dll && bytes>0x76302au &&
        api->code_matches &&
        api->code_matches(dll+0x762f87u,"4C 8B 66 50 48 8B 0C D8 4C 8D 3C DB") &&
        api->code_matches(dll+0x763020u,"F3 43 0F 59 14 FC F3 0F 5C F2");
}

/* The stock status handlers use 50 for heat and 51 for cold. The hot
 * handler also updates avatar stamina. Only a positive avatar status is
 * evidence of climate: missing statuses can also mean the avatar is loading. */
static MlClimate ml_climate_avatar(HfMod *mod){
 const HfApi *api=HF_API(mod);
 HfStatusReceivers *receivers=hf_global_StatusReceivers(mod);
 const HfAvatarManager *avatars=hf_global_AvatarManager(mod);
 HfFn_HasStatus has=hf_fn_HasStatus(mod);
 if(!receivers || !avatars || !has || !ml_climate_witness(api))return ML_CLIMATE_UNKNOWN;
 enum {HOT_STATUS=50,COLD_STATUS=51};
 size_t bytes=0;
 const uintptr_t dll=api->module_base("game.dll",&bytes);
 uintptr_t definitions[2]={0};
 uint32_t ids[2]={0}, count=0;
 if(bytes<0x37c5df0u ||
    !api->code_matches(dll+0x69b2e4u,"48 8D 0D 65 A9 12 03 4A 8B 04 E1") ||
    api->read(dll+0x37c5c50u+HOT_STATUS*8u,definitions,sizeof definitions) ||
    !definitions[0] || !definitions[1] ||
    api->read(definitions[0],&ids[0],4) || api->read(definitions[1],&ids[1],4) ||
    ids[0]!=HOT_STATUS || ids[1]!=COLD_STATUS ||
    api->read((uintptr_t)&avatars->simulated,&count,4) || count>EXOLAB_SQUAD_SIZE)
  return ML_CLIMATE_UNKNOWN;
 unsigned climates=0;
 for(unsigned i=0;i<count;i++){
  uintptr_t descriptor=0;
  uint32_t avatar=0;
  if(api->read((uintptr_t)avatars+0x110u+i*8u,&descriptor,8) || !descriptor ||
     api->read(descriptor+8,&avatar,4) || !avatar || avatar==UINT32_MAX)continue;
  if(has(receivers,avatar,HOT_STATUS))climates|=1u;
  if(has(receivers,avatar,COLD_STATUS))climates|=2u;
 }
 return climates==1u?ML_CLIMATE_HOT:climates==2u?ML_CLIMATE_COLD:ML_CLIMATE_UNKNOWN;
}

static MlClimate ml_climate_weapon(HfMod *mod){
 const HfApi *api=HF_API(mod);
 if(!ml_climate_witness(api))return ML_CLIMATE_UNKNOWN;
 const HfWeaponHeats *heats=hf_global_WeaponHeats(mod);
 uint32_t count=0;
 uintptr_t descriptors=0,rows=0;
 if(!heats || api->read((uintptr_t)&heats->count,&count,sizeof count) || !count || count>512 ||
    api->read((uintptr_t)&heats->descriptors,&descriptors,sizeof descriptors) || !descriptors ||
    api->read((uintptr_t)heats+0x50,&rows,sizeof rows) || !rows)return ML_CLIMATE_UNKNOWN;
 uintptr_t instances[512];
 if(api->read(descriptors,instances,count*sizeof *instances))return ML_CLIMATE_UNKNOWN;
 MlClimate observed=ML_CLIMATE_UNKNOWN;
 for(unsigned i=0;i<count;i++){
  uint64_t resource=0;
  if(!instances[i] || api->read(instances[i],&resource,sizeof resource))continue;
  switch(resource){
   case HF_ENTITY_LAS5_SCYTHE:case HF_ENTITY_LAS16_SICKLE:case HF_ENTITY_LAS17_DOUBLEEDGE_SICKLE:
   case HF_ENTITY_LAS98_LASER_CANNON:case HF_ENTITY_LAS7_DAGGER:break;
   default:continue;
  }
  const HfWeaponHeat *record=hf_record(mod,resource,HfWeaponHeat);
  float live=0;
  if(!record || api->read(rows+72u*i,&live,sizeof live))continue;
  const MlClimate sample=ml_climate_cooling_sample(live,record->cooling_multiplier_hot,
                                                   record->cooling_multiplier_cold);
  if(ml_climate_mission.native_reports<5u){
   ml_climate_mission.native_reports++;
   api->log(mod,"EXOLAB CLIMATE: native weapon=%016llx live=%.3f hot=%.3f cold=%.3f sample=%u",
            (unsigned long long)resource,(double)live,(double)record->cooling_multiplier_hot,
            (double)record->cooling_multiplier_cold,(unsigned)sample);
  }
  if(!sample)continue;
  if(observed && sample!=observed)return ML_CLIMATE_UNKNOWN;
  observed=sample;
 }
 return observed;
}

static void ml_climate_apply(HfMod *mod,MlClimate profile){
 if(profile==ml_climate_mission.profile)return;
 static const char *const names[]={"unverified","temperate","extreme cold","intense heat"};
 ml_climate_mission.profile=profile;
 ml_runtime_set_climate(profile);
 __atomic_store_n(&ml_climate_hud_profile,profile,__ATOMIC_RELEASE);
 const MlClimateHeat rates=ml_climate_heat(profile,0);
 HF_API(mod)->log(mod,"EXOLAB CLIMATE: %s role=%u capacity=x%.3f cooling=x%.2f%s",
                 names[profile],ml_coop_role,(double)rates.capacity_mul,
                 (double)rates.cooling_mul,profile==ML_CLIMATE_COLD?" delay capped at 0.10s":"");
}

static void ml_climate_tick(HfMod *mod,uint32_t state,float dt){
 const HfApi *api=HF_API(mod);
 if(state!=HF_STATE_MISSION){
  if(ml_climate_mission.active){
   if(ml_coop_role==HF_SESSION_HOST && api->share_set)
    api->share_set(mod,ML_CLIMATE_SHARE_KEY,NULL,0);
   __builtin_memset(&ml_climate_mission,0,sizeof ml_climate_mission);
   ml_runtime_set_climate(ML_CLIMATE_UNKNOWN);
   __atomic_store_n(&ml_climate_hud_profile,ML_CLIMATE_UNKNOWN,__ATOMIC_RELEASE);
  }
  return;
 }
 ml_climate_mission.active=1;
 if(dt>0.f && dt<=1.f){
  ml_climate_mission.elapsed+=dt;
  ml_climate_mission.poll-=dt;
 }
 if(ml_climate_mission.poll>0.f)return;
 ml_climate_mission.poll=.75f;
 if(ml_coop_role==HF_SESSION_JOINER){
  uint32_t row=0;
  ml_climate_mission.shared=ML_CLIMATE_UNKNOWN;
  if(api->share_get && api->share_get(mod,ML_CLIMATE_SHARE_KEY,&row,sizeof row)==sizeof row && row<=ML_CLIMATE_HOT)
   ml_climate_apply(mod,(MlClimate)row);
  else ml_climate_apply(mod,ML_CLIMATE_UNKNOWN);
  return;
 }
 /* Climate applies mission-wide. Once an extreme is confirmed, retain it
    through weapon drops, deaths, and equipment changes. */
 if(ml_climate_mission.profile<=ML_CLIMATE_TEMPERATE){
  const MlClimate avatar=ml_climate_avatar(mod);
  const MlClimate weapon=ml_climate_weapon(mod);
  const MlClimate sample=avatar && weapon>ML_CLIMATE_TEMPERATE && avatar!=weapon?ML_CLIMATE_UNKNOWN:
                         avatar?avatar:weapon;
  if(sample!=ml_climate_mission.candidate){
   ml_climate_mission.candidate=sample;
   ml_climate_mission.samples=1;
  }else if(ml_climate_mission.samples<2)ml_climate_mission.samples++;
  if(sample && ml_climate_mission.samples>=2 && sample!=ml_climate_mission.profile){
   api->log(mod,"EXOLAB CLIMATE: verified source=%s",avatar?"native avatar status":"native weapon cooling");
   ml_climate_apply(mod,sample);
  }
  if(!ml_climate_mission.profile && !ml_climate_mission.logged_unknown && ml_climate_mission.elapsed>=12.f){
   ml_climate_mission.logged_unknown=1;
   api->log(mod,"EXOLAB CLIMATE: no verified mission climate yet; neutral reactor rates");
  }
 }
 if(ml_coop_role==HF_SESSION_HOST && api->share_set &&
    ml_climate_mission.shared!=ml_climate_mission.profile){
  uint32_t row=ml_climate_mission.profile;
  if(!api->share_set(mod,ML_CLIMATE_SHARE_KEY,&row,sizeof row))
   ml_climate_mission.shared=ml_climate_mission.profile;
 }
}
#endif
