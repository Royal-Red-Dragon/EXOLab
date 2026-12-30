#ifndef EXOLAB_GUILLOTINE_RUNTIME_H
#define EXOLAB_GUILLOTINE_RUNTIME_H

#include "ml_fire_account.h"

typedef struct MlGuillotineArm {
 uintptr_t descriptor;
 uint32_t entity,pulse,feed;
 unsigned held_firing,status;
 MlFireMeter meter;
 float windup;
} MlGuillotineArm;
static MlGuillotineArm ml_guillotine_arms[2];
static uint32_t ml_guillotine_chassis,ml_guillotine_unit;
static uint32_t ml_guillotine_blocked;
static float ml_guillotine_release_delay;
static unsigned ml_guillotine_release_reports;
static float ml_guillotine_charge_scale=1.f,ml_guillotine_damage_scale=1.f;
static HfFn_BeamWeaponUpdate ml_guillotine_update_next;
static HfFn_BeamTypeOf ml_guillotine_type_next;

typedef struct MlGuillotineBeamUpdate {
 uint32_t shooting;
} MlGuillotineBeamUpdate;
static _Thread_local MlGuillotineBeamUpdate *ml_guillotine_update;

static MlGuillotineArm *ml_guillotine_arm(uint32_t weapon){
 if(weapon)for(unsigned i=0;i<2;i++)
  if(weapon==__atomic_load_n(&ml_guillotine_arms[i].entity,__ATOMIC_ACQUIRE))
   return &ml_guillotine_arms[i];
 return NULL;
}

static void ml_guillotine_observe(uint32_t weapon){
 MlGuillotineArm *arm=ml_guillotine_arm(weapon);
 if(!arm)return;
 if(ml_guillotine_update)ml_guillotine_update->shooting=weapon;
 __atomic_store_n(&arm->pulse,1u,__ATOMIC_RELAXED);
}

static void ml_guillotine_heat_step(uint64_t context,uint32_t weapon,uint8_t arg){
 ml_guillotine_observe(weapon);
 ml_guillotine_heat_next(context,weapon,arg);
}

extern uint32_t exolab_wrench_type(uint32_t,uint32_t);
static uint32_t ml_guillotine_beam_type(void *beams,uint32_t weapon){
 uint32_t type=ml_guillotine_type_next(beams,weapon);
 if(ml_guillotine_update && type==ml_guillotine_beam)ml_guillotine_observe(weapon);
 return exolab_wrench_type(type,weapon);
}

static void ml_guillotine_beam_update(void *beams,uint32_t index,float dt){
 MlGuillotineBeamUpdate event={0};
 MlGuillotineBeamUpdate *previous=ml_guillotine_update;
 ml_guillotine_update=&event;
 ml_guillotine_update_next(beams,index,dt);
 ml_guillotine_update=previous;
}

static void *ml_guillotine_heat_record(void *descriptor){
 HfWeaponHeat *record=ml_guillotine_record_next(descriptor);
 if(!record || !descriptor)return record;
 for(unsigned side=0;side<2;side++){
  const MlGuillotineArm *arm=&ml_guillotine_arms[side];
  if((uintptr_t)descriptor!=__atomic_load_n(&arm->descriptor,__ATOMIC_ACQUIRE))continue;
  uint32_t blocked=__atomic_load_n(&ml_guillotine_blocked,__ATOMIC_ACQUIRE);
  float scale;
  __atomic_load(&ml_guillotine_charge_scale,&scale,__ATOMIC_ACQUIRE);
  if(!blocked && scale==1.f)break;
  static _Thread_local HfWeaponHeat live[2];
  live[side]=*record;
  if(blocked){
   live[side].firing_charge=1000000.f;
   live[side].charge_gain_per_second=0.f;
  }else live[side].charge_gain_per_second*=scale;
  return &live[side];
 }
 return record;
}

static float ml_guillotine_damage_factor(uint32_t weapon,uint32_t kind){
 if(!ml_guillotine_arm(weapon) &&
    !(kind==3 && ml_guillotine_update && ml_guillotine_update->shooting))return 1.f;
 float scale;
 __atomic_load(&ml_guillotine_damage_scale,&scale,__ATOMIC_ACQUIRE);
 return scale;
}

static uint32_t ml_guillotine_status(uint32_t weapon){
 const MlGuillotineArm *arm=ml_guillotine_arm(weapon);
 if(!arm)return ML_ENERGY_READY;
 return __atomic_load_n(&ml_guillotine_blocked,__ATOMIC_ACQUIRE)?ML_ENERGY_COOLING:arm->status;
}

#define ML_GUILLOTINE_RELEASE_MESSAGE UINT32_C(0x45587406)
typedef struct MlGuillotineReleaseMessage {
 uint32_t kind,hull,weapon;
} MlGuillotineReleaseMessage;

static void ml_guillotine_release_send(HfMod *mod,uint32_t hull,uint32_t weapon){
 const HfApi *api=HF_API(mod);
 HfFn_EntityToNetwork network=hf_fn_EntityToNetwork(mod);
 if(ml_coop_role==HF_SESSION_SOLO || !api->send || !network)return;
 const MlGuillotineReleaseMessage msg={ML_GUILLOTINE_RELEASE_MESSAGE,network(hull),network(weapon)};
 if(msg.hull<0x7fffu && msg.weapon<0x7fffu)api->send(mod,HF_TO_ALL,&msg,sizeof msg);
}

static void ml_guillotine_release_receive(HfMod *mod,const HfMessageEvent *event){
 if(!event->from || event->bytes!=sizeof(MlGuillotineReleaseMessage))return;
 MlGuillotineReleaseMessage msg;
 __builtin_memcpy(&msg,event->data,sizeof msg);
 if(msg.kind!=ML_GUILLOTINE_RELEASE_MESSAGE || msg.hull>=0x7fffu || msg.weapon>=0x7fffu)return;
 const HfApi *api=HF_API(mod);
 if(!api->entity_of_network || !api->is_authority)return;
 const uint32_t hull=api->entity_of_network(mod,msg.hull);
 const uint32_t weapon=api->entity_of_network(mod,msg.weapon);
 MlTurretEntity chassis,arm;
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(mod);
 uint32_t children[5];
 if(!ml_turret_describe(mod,lookup,hull,&chassis) || chassis.network!=msg.hull ||
    !exolab_chassis_frame(chassis.resource) || !ml_turret_describe(mod,lookup,weapon,&arm) ||
    arm.network!=msg.weapon || ml_energy_arm_type(arm.resource)!=MLA_HEAT_FEED ||
    api->is_authority(mod,weapon)!=0 || !ml_turret_mount_children(mod,hull,children) ||
    (children[0]!=weapon && children[1]!=weapon) || !ml_coop_peer_driving(mod,event->from,hull))return;
 HfFn_WeaponApplyReplicatedTrigger trigger=hf_fn_WeaponApplyReplicatedTrigger(mod);
 HfWeaponManager *weapons=hf_global_WeaponManager(mod);
 if(!trigger || !weapons)return;
 const uint32_t released=0;
 uint32_t cursor=0;
 trigger(weapons,weapon,(const uint8_t*)&released,&cursor);
 if(ml_guillotine_release_reports++<12u)
  api->log(mod,"EXOLAB ENERGY: observer released overheated beam weapon=%u",weapon);
}

static void ml_guillotine_tick(HfMod *mod,MlSnapshot *s,int piloting,int controls_blocked,float dt){
 uint32_t children[5]={0},rotor_units[2]={0};
 const int same=piloting && s->entity==ml_guillotine_chassis && s->unit==ml_guillotine_unit;
 int mounted=piloting && ml_turret_mount_children(mod,s->entity,children);
 /* Revalidate old IDs via the descriptor on a single transient lookup failure. */
 static unsigned missed;
 if(mounted || !same)missed=0;
 else if(missed++==0)for(unsigned i=0;i<2;i++)children[i]=ml_guillotine_arms[i].entity;
 ml_guillotine_chassis=piloting?s->entity:0;
 ml_guillotine_unit=piloting?s->unit:0;
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(mod);
 const MlRuntimeApi *runtime=mechlab_get_api(ML_RUNTIME_ABI);
 const MlEnergyApi *energy=mechlab_get_energy_api(ML_ENERGY_ABI);
 MlEnergyPower power={.size=sizeof power,.can_fire=1,.charge_time_multiplier=1.f,.damage_multiplier=1.f};
 if(piloting)energy->get_power(s->entity,s->unit,&power);
 if(!same && piloting)ml_map_reset();

 const int can_fire=power.can_fire;
 const int input_active=piloting && !controls_blocked && !ml_health_map_open() && ml_mouse_game_window();
 const float elapsed=ml_fire_elapsed(dt);
 static unsigned reports;
 float generated_heat=0.f;
 for(unsigned side=0;side<2;side++){
  MlGuillotineArm *arm=&ml_guillotine_arms[side];
  MlTurretEntity child;
  uint8_t *descriptor=ml_turret_describe(mod,lookup,children[side],&child);
  uint32_t feed=descriptor?ml_energy_arm_type(child.resource):0;
  uint32_t entity=feed?child.entity:0;
  if(feed==MLA_PULSE_HEAT_FEED){
   rotor_units[side]=child.unit;
   if(!(ml_bolt_watch.seen&(1u<<side))){
    ml_bolt_watch.seen|=1u<<side;
    ml_bolt_inspect(mod,side?"right mounted":"left mounted");
   }
  }
  if(!feed)descriptor=NULL;
  __atomic_store_n(&arm->feed,feed,__ATOMIC_RELEASE);
  float rate=feed==MLA_PULSE_HEAT_FEED?ML_GLADIUS_HEAT_PER_SEC:ML_GUILLOTINE_HEAT_PER_SEC;
  uint32_t previous=__atomic_exchange_n(&arm->entity,entity,__ATOMIC_ACQ_REL);
  __atomic_store_n(&arm->descriptor,(uintptr_t)descriptor,__ATOMIC_RELEASE);
  const unsigned pulse=__atomic_exchange_n(&arm->pulse,0u,__ATOMIC_ACQ_REL);
  const int held=input_active && g_smoke_key_query && ((g_smoke_key_query(side?0x02:0x01)&0x8000) || exolab_pad_key(side?0x02:0x01));
  arm->status=ML_ENERGY_READY;
  if(!entity || !same || entity!=previous || !can_fire){
   arm->meter=(MlFireMeter){0};
   arm->held_firing=0;
   arm->windup=0.f;
   continue;
  }
  if(!arm->windup){
   const HfWeaponHeat *heat=hf_record(mod,child.resource,HfWeaponHeat);
   if(heat && heat->charge_gain_per_second>0.f)
    arm->windup=heat->firing_charge/heat->charge_gain_per_second;
  }
  if(pulse && ml_health_map_open())ml_map_reset();
  const float seconds=ml_fire_seconds(&arm->meter,pulse,held,elapsed,
      arm->windup*power.charge_time_multiplier);
  if(((pulse && !input_active) || (seconds>0.f && !arm->meter.confirmed && !arm->held_firing)) && reports<8){
   reports++;
   HF_API(mod)->log(mod,"EXOLAB ENERGY: frame=%u arm=%u native=%u held=%d input=%d heat step=%.3f",
    s->entity,entity,pulse,held,input_active,(double)(seconds*rate));
  }
  arm->held_firing=seconds>0.f;
  if(seconds>0.f || arm->meter.confirmed)arm->status=ML_ENERGY_FIRING;
  else if(held)arm->status=ML_ENERGY_CHARGING;
  generated_heat+=seconds*rate;
 }
 if(generated_heat>0.f){
  if(!runtime->generate_heat(s->entity,s->unit,generated_heat) && reports++<8)
   HF_API(mod)->log(mod,"EXOLAB ENERGY: heat adjustment rejected frame=%u unit=%u",s->entity,s->unit);
  runtime->get_snapshot(s->entity,s->unit,s);
  energy->get_power(s->entity,s->unit,&power);
 }
 float charge_scale=power.charge_time_multiplier>0.f?1.f/power.charge_time_multiplier:1.f;
 __atomic_store(&ml_guillotine_charge_scale,&charge_scale,__ATOMIC_RELEASE);
 __atomic_store(&ml_guillotine_damage_scale,&power.damage_multiplier,__ATOMIC_RELEASE);
 uint32_t blocked=piloting && !power.can_fire;
 const uint32_t was_blocked=__atomic_exchange_n(&ml_guillotine_blocked,blocked,__ATOMIC_ACQ_REL);
 if(!blocked || !was_blocked || !same)ml_guillotine_release_delay=0.f;
 else ml_guillotine_release_delay-=elapsed;
 if(piloting && was_blocked!=blocked &&
    (__atomic_load_n(&ml_guillotine_arms[0].entity,__ATOMIC_ACQUIRE) ||
     __atomic_load_n(&ml_guillotine_arms[1].entity,__ATOMIC_ACQUIRE)))
  HF_API(mod)->log(mod,"EXOLAB ENERGY: %s frame=%u heat=%.2f/%.2f",
                   blocked?"locked":"recovered",s->entity,(double)s->heat,(double)s->max_heat);
 if(blocked){
  HfFn_WeaponApplyReplicatedTrigger trigger=hf_fn_WeaponApplyReplicatedTrigger(mod);
  HfWeaponManager *weapons=hf_global_WeaponManager(mod);
  const uint32_t released=0;
  for(unsigned side=0;side<2;side++){
   MlGuillotineArm *arm=&ml_guillotine_arms[side];
   uint32_t entity=__atomic_load_n(&arm->entity,__ATOMIC_ACQUIRE);
   uint32_t cursor=0;
   /* Gladius uses the Sickle charge gate. The beam donor needs its established release. */
   if(entity && trigger && weapons && HF_API(mod)->is_authority && HF_API(mod)->is_authority(mod,entity)==1 &&
      __atomic_load_n(&arm->feed,__ATOMIC_ACQUIRE)==MLA_HEAT_FEED){
    trigger(weapons,entity,(const uint8_t*)&released,&cursor);
    if(ml_guillotine_release_delay<=0.f)ml_guillotine_release_send(mod,s->entity,entity);
   }
   arm->held_firing=0;
   arm->meter=(MlFireMeter){0};
  }
  if(ml_guillotine_release_delay<=0.f)ml_guillotine_release_delay=.25f;
 }
 for(unsigned side=0;side<2;side++)
  ml_gladius_rotor_step(mod,&ml_gladius_rotors[side],side,rotor_units[side],
                        !blocked && ml_guillotine_arms[side].status==ML_ENERGY_FIRING,dt);
}

#endif
