#ifndef EXOLAB_EXPANSION_RUNTIME_H
#define EXOLAB_EXPANSION_RUNTIME_H

typedef struct MlExpansionArm {
 uint32_t entity,unit;
 HsgMode mode;unsigned hsg_side,socket_cached;float socket_rest[3],flash_delay;
 int feed,held,interlock,forcing,purge_pending,muzzle_armed;
 int last_rounds,sampled_pose;
 unsigned reload_tier;
 uint32_t reload_voice;
 float charge_seconds,reload_remaining,strike_remaining;
} MlExpansionArm;
static MlExpansionArm ml_expansion_arms[2];
static uint32_t ml_expansion_chassis;
static int ml_expansion_reload_down;
static HfFn_WeaponChargeUpdate ml_native_charge_update;
static HfFn_ChargeRelease ml_native_charge_release;
static HfFn_GenericFire ml_native_tesla_fire;
static unsigned ml_tesla_native_reports[2],ml_tesla_rpc_reports;
static _Thread_local uint32_t ml_tesla_release_weapon;
static HfFn_WeaponUpdate ml_native_weapon_update;
static HfFn_WeaponChargeRecord ml_native_charge_record;
static float ml_expansion_charge_scale=1.f;
int exolab_rig_socket_pose(HfMod *mod,uint32_t unit,uint32_t socket,float pose[16]);
#include "ml_tesla_muzzle_trial.h"
#include "ml_piledriver_runtime.h"
static void ml_expansion_howitzer_reload(HfMod*,MlExpansionArm*,const void*,HfWeaponManager*,HfFn_MagazineRounds,int,float,float);
#include "ml_hsg_runtime.h"
#include "ml_amc_runtime.h"

static MlExpansionArm *ml_expansion_arm(uint32_t weapon){
 if(weapon)for(unsigned side=0;side<2;side++)
  if(ml_expansion_arms[side].entity==weapon)return &ml_expansion_arms[side];
 return NULL;
}

static int ml_tesla_muzzle_active(uint32_t weapon,uint32_t unit){
 const MlExpansionArm *arm=ml_expansion_arm(weapon);
 return arm && arm->unit==unit && arm->feed==MLA_TESLA_FEED && (arm->held || arm->muzzle_armed);
}

static void ml_expansion_release_trigger(void *weapons,uint32_t weapon){
 HfFn_WeaponApplyReplicatedTrigger trigger=hf_fn_WeaponApplyReplicatedTrigger(g_mod);
 uint32_t cursor=0;
 const uint32_t released=0;
 if(trigger && weapons)trigger(weapons,weapon,(const uint8_t*)&released,&cursor);
}

static void ml_expansion_charge_update(void *charges,float dt){
 HfWeaponManager *weapons=hf_global_WeaponManager(g_mod);
 for(unsigned side=0;side<2;side++){
  const MlExpansionArm *arm=&ml_expansion_arms[side];
  if(arm->entity && arm->interlock && (arm->feed==MLA_TESLA_FEED || arm->feed==MLA_RAIL_FEED))
   ml_expansion_release_trigger(weapons,arm->entity);
 }
 ml_native_charge_update(charges,dt);
}

static void ml_expansion_charge_release(void *charges,void *descriptor){
 MlCombatOwner identity;
 MlExpansionArm *arm=NULL;
 if(descriptor && !HF_API(g_mod)->read((uintptr_t)descriptor,&identity,sizeof identity)){
  arm=ml_expansion_arm(identity.entity);
  if(arm && arm->unit!=identity.unit)arm=NULL;
  if(arm && arm->interlock)return;
 }
 const uint32_t outer=ml_tesla_release_weapon;
 ml_tesla_release_weapon=arm && arm->feed==MLA_TESLA_FEED?arm->entity:0;
 const MlTeslaMuzzleScope muzzle_outer=ml_tesla_muzzle_scope;
 ml_tesla_muzzle_scope=(MlTeslaMuzzleScope){.unit=ml_tesla_release_weapon?arm->unit:0};
 ml_native_charge_release(charges,descriptor);
 ml_tesla_muzzle_scope=muzzle_outer;
 ml_tesla_release_weapon=outer;
}

static void ml_tesla_fire(uint64_t rcx,uint64_t unused,uint32_t weapon,uint64_t r9,uint32_t s5,
                          uint32_t type,uint64_t s7,uint32_t s8,float s9,float s10,float s11,uint8_t s12){
 const int pilot=weapon && weapon==ml_tesla_release_weapon;
 const MlTeslaMuzzleScope outer=ml_tesla_muzzle_scope;
 MlCombatOwner owner;
 const int observer=!pilot && ml_coop_role!=HF_SESSION_SOLO &&
    ml_combat_owner(g_mod,weapon,&owner) && owner.unit && ml_expansion_feed(owner.resource)==MLA_TESLA_FEED;
 /* Render from the local replica's muzzle if the engine already received a
    fire event. Never generate or resend gameplay fire on the observer. */
 if(observer)ml_tesla_muzzle_scope=(MlTeslaMuzzleScope){.unit=owner.unit};
 ml_native_tesla_fire(rcx,unused,weapon,r9,s5,type,s7,s8,s9,s10,s11,s12);
 if(observer)ml_tesla_muzzle_scope=outer;
 if((pilot || observer) && ml_coop_role!=HF_SESSION_SOLO &&
    __atomic_fetch_add(&ml_tesla_native_reports[pilot?0:1],1u,__ATOMIC_RELAXED)<16u)
  HF_API(g_mod)->log(g_mod,"EXOLAB TESLA COOP: native fire weapon=%u type=%u view=%s",
                     weapon,type,pilot?"pilot":"observer");
 if(!pilot)return;
 MlExpansionArm *arm=ml_expansion_arm(weapon);
 if(arm && arm->feed==MLA_TESLA_FEED){
  arm->purge_pending=1;
  arm->muzzle_armed=1;
 }
}

static int ml_tesla_trace_fire_rpc(HfMod *mod,const HfRpcEvent *event,void *unused){
 (void)unused;
 const HfApi *api=HF_API(mod);
 if(!api->entity_of_network || ml_coop_role==HF_SESSION_SOLO)return HF_RPC_KEEP;
 int32_t ids[2]={-1,-1};
 HfRpc_fire_single_round simple;
 HfRpc_fire_single_round_advanced advanced;
 HfRpc_fire_mounted_weapon mounted;
 if(!hf_rpc_fire_single_round_read(event,&simple))ids[0]=simple.entity;
 else if(!hf_rpc_fire_single_round_advanced_read(event,&advanced))ids[0]=advanced.entity;
 else if(!hf_rpc_fire_mounted_weapon_read(event,&mounted)){
  ids[0]=mounted.entity;
  ids[1]=mounted.entity_2;
 }
 for(unsigned i=0;i<2;i++){
  if(ids[i]<0 || ids[i]>=0x7fff)continue;
  const uint32_t weapon=api->entity_of_network(mod,(uint32_t)ids[i]);
  MlCombatOwner owner;
  if(!ml_combat_owner(mod,weapon,&owner) || ml_expansion_feed(owner.resource)!=MLA_TESLA_FEED)continue;
  if(__atomic_fetch_add(&ml_tesla_rpc_reports,1u,__ATOMIC_RELAXED)<24u)
   api->log(mod,"EXOLAB TESLA COOP: incoming fire rpc=%08x net=%d weapon=%u",event->rpc,ids[i],weapon);
  break;
 }
 return HF_RPC_KEEP;
}

static void *ml_expansion_charge_record(void *descriptor){
 HfWeaponCharge *native=ml_native_charge_record(descriptor);
 if(!native || !descriptor)return native;
 MlCombatOwner identity;
 if(HF_API(g_mod)->read((uintptr_t)descriptor,&identity,sizeof identity))return native;
 MlExpansionArm *arm=ml_expansion_arm(identity.entity);
 if(!arm || arm->unit!=identity.unit || (arm->feed!=MLA_RAIL_FEED && arm->feed!=MLA_TESLA_FEED))return native;
 if(ml_expansion_charge_scale==1.f && !arm->forcing)return native;
 static _Thread_local HfWeaponCharge scaled[2];
 HfWeaponCharge *record=&scaled[arm-ml_expansion_arms];
 *record=*native;
 record->level_1*=ml_expansion_charge_scale;
 record->level_2*=ml_expansion_charge_scale;
 record->level_3*=ml_expansion_charge_scale;
 if(arm->forcing)record->level_1=0.f;
 return record;
}

extern void exolab_wrench_interlock(void *);
static void ml_expansion_weapon_update(void *weapons,float dt){
 exolab_wrench_interlock(weapons);
 for(unsigned side=0;side<2;side++){
  const MlExpansionArm *arm=&ml_expansion_arms[side];
  if(arm->entity && arm->interlock)ml_expansion_release_trigger(weapons,arm->entity);
 }
 ml_native_weapon_update(weapons,dt);
}

static unsigned ml_expansion_hud_status(uint32_t weapon){
 const MlExpansionArm *arm=ml_expansion_arm(weapon);
 if(!arm)return ML_ENERGY_READY;
 if(arm->interlock)return ML_ENERGY_COOLING;
 if(!arm->held)return ML_ENERGY_READY;
 return ml_spray_uses_fuel(arm->feed)?ML_ENERGY_FIRING:ML_ENERGY_CHARGING;
}

static unsigned ml_expansion_reload_seconds(uint32_t weapon){
 const MlExpansionArm *arm=ml_expansion_arm(weapon);
 if(!arm || !ml_single_round_reload(arm->feed) || arm->reload_remaining<=0.f)return 0;
 unsigned seconds=(unsigned)arm->reload_remaining;
 return seconds+(arm->reload_remaining>(float)seconds);
}

static int ml_howitzer_native_reload_blocked(uint32_t weapon){
 return ml_single_round_reload(ml_expansion_feed(ml_trace_resource(weapon)));
}

static uintptr_t ml_howitzer_magazine(HfMod *mod,uint32_t weapon,const void *owner,uint32_t live[2]){
 const HfApi *api=HF_API(mod);
 HfWeaponMagazines *magazines=hf_global_WeaponMagazines(mod);
 uint32_t index;
 uintptr_t records=0,descriptors=0,descriptor=0;
 if(!owner || !magazines || !exolab_component_index(api,(uintptr_t)&magazines->hash,weapon,&index) ||
    api->read((uintptr_t)&magazines->descriptors,&descriptors,8) || !descriptors ||
    api->read(descriptors+8ull*index,&descriptor,8) || descriptor!=(uintptr_t)owner ||
    api->read((uintptr_t)&magazines->live,&records,8) || !records)return 0;
 uintptr_t row=records+12ull*index;
 return !api->read(row,live,2*sizeof *live) && live[0]<=2047u && live[1]<=4u?row:0;
}

static uintptr_t ml_howitzer_reserve_row(HfMod *mod,uint32_t weapon,uint32_t live[2],unsigned *capacity){
 MlCombatOwner identity={0};
 const void *owner=ml_combat_owner(mod,weapon,&identity);
 if(!owner || !ml_single_round_reload(ml_expansion_feed(identity.resource)))return 0;
 HfFn_WeaponMagazineRecord get=hf_fn_WeaponMagazineRecord(mod);
 const HfWeaponMagazine *record=get?get((void*)owner):NULL;
 if(!record)record=hf_record(mod,identity.resource,HfWeaponMagazine);
 unsigned starting=0;
 if(!record || HF_API(mod)->read((uintptr_t)&record->max_magazines,capacity,sizeof *capacity) ||
    HF_API(mod)->read((uintptr_t)&record->starting_magazines,&starting,sizeof starting))return 0;
 if(starting>*capacity)*capacity=starting;
 if(!*capacity || *capacity>2047u)return 0;
 return ml_howitzer_magazine(mod,weapon,owner,live);
}

int exolab_howitzer_reserve(HfMod *mod,uint32_t weapon,unsigned *reserve,unsigned *capacity){
 uint32_t live[2];
 if(!ml_howitzer_reserve_row(mod,weapon,live,capacity))return 0;
 *reserve=live[0];
 return 1;
}

int exolab_howitzer_restock(HfMod *mod,uint32_t weapon,unsigned dose){
 const HfApi *api=HF_API(mod);
 if(!api->is_authority || api->is_authority(mod,weapon)!=1 || !api->write_u32_if)return 0;
 uint32_t live[2];
 unsigned capacity=0;
 uintptr_t row=ml_howitzer_reserve_row(mod,weapon,live,&capacity);
 if(!row || live[0]>=capacity || !dose)return 0;
 if(dose>capacity-live[0])dose=capacity-live[0];
 HfFn_EntityToNetwork network_of=hf_fn_EntityToNetwork(mod);
 HfFn_QueueFieldWrite queue=hf_fn_QueueFieldWrite(mod);
 uint32_t network=network_of?network_of(weapon):0x7fffu;
 if(api->write_u32_if(mod,row,live[0],live[0]+dose))return 0;
 if(queue && network<0x7fffu)queue(network,0xEC64918Bu,(void*)row);
 return (int)dose;
}

static void ml_expansion_howitzer_reload(HfMod *mod,MlExpansionArm *arm,const void *owner,
                                       HfWeaponManager *weapons,HfFn_MagazineRounds rounds,
                                       int edge,float elapsed,float reload_scale){
 const HfApi *api=HF_API(mod);
 if(!rounds || !weapons || rounds(weapons,arm->entity)!=0){
  arm->reload_remaining=0.f;
  return;
 }
 uint32_t live[2];
 uintptr_t row=ml_howitzer_magazine(mod,arm->entity,owner,live);
 if(!row || !live[0] || live[1]){
  arm->reload_remaining=0.f;
  return;
 }
 if(arm->reload_remaining<=0.f){
  if(!edge)return;
   arm->reload_remaining=arm->feed==MLA_HSG_FEED?HSG_SECONDS*reload_scale:arm->feed==MLA_PILEDRIVER_FEED?
   ML_PILEDRIVER_RELOAD_SECONDS*reload_scale:(arm->feed==MLA_AMC_FEED?ML_AMC_RELOAD_SECONDS:ML_HOWITZER_RELOAD_SECONDS)*reload_scale;
  return;
 }
 arm->reload_remaining-=elapsed;
 if(arm->reload_remaining>0.f)return;
 HfFn_AddMagazineRounds add=hf_fn_AddMagazineRounds(mod);
 HfFn_QueueFieldWrite queue=hf_fn_QueueFieldWrite(mod);
 HfFn_EntityToNetwork network_of=hf_fn_EntityToNetwork(mod);
 uint32_t network=network_of?network_of(arm->entity):0x7fffu;
 if(!add || !api->write_u32_if ||
    (ml_coop_role!=HF_SESSION_SOLO && (!queue || network==0x7fffu)) ||
    api->write_u32_if(mod,row,live[0],live[0]-1u))return;
 const int size=arm->feed==MLA_HSG_FEED?3:arm->feed==MLA_AMC_FEED?4:1;
 add(NULL,arm->entity,size);
 if(rounds(weapons,arm->entity)!=size){
  api->write_u32_if(mod,row,live[0]-1u,live[0]);
  api->log(mod,"EXOLAB HOWITZER: refill failed for weapon %u",arm->entity);
  return;
 }
 /* The native refill queues the chambered count. Replicate the separate
    reserve field from the stable live row rather than a stack value. */
 if(queue && network!=0x7fffu)queue(network,0xEC64918Bu,(void*)row);
 api->log(mod,"EXOLAB HOWITZER: reloaded weapon=%u reserve=%u",arm->entity,live[0]-1u);
}

static void ml_expansion_rail_discharge(HfMod *mod,MlExpansionArm *arm,HfWeaponManager *weapons,
                                       HfFn_MagazineRounds rounds){
 MlCombatOwner identity;
 const void *owner=ml_combat_owner(mod,arm->entity,&identity);
 HfWeaponCharges *charges=hf_global_WeaponCharges(mod);
 if(!owner || identity.unit!=arm->unit || !charges || !ml_native_charge_release || !weapons || !rounds)return;
 int32_t before=rounds(weapons,arm->entity);
 if(before<=0)return;
 /* Release while the charge still exists. Clearing the trigger first
    takes the cancellation path for a reactor-interlocked weapon. */
 arm->forcing=1;
 ml_native_charge_release(charges,(void*)owner);
 arm->forcing=0;
 HF_API(mod)->log(mod,"EXOLAB LIBERTAS: overheat release weapon=%u ammo=%d->%d",
                      arm->entity,before,rounds(weapons,arm->entity));
}

static void ml_expansion_tick(HfMod *mod,MlSnapshot *s,int piloting,int blocked,float dt){
 if(ML_ENABLE_TESLA)ml_tesla_muzzle_trial_tick(mod,dt);
 const HfApi *api=HF_API(mod);
 const MlRuntimeApi *runtime=mechlab_get_api(ML_RUNTIME_ABI);
 uint32_t children[5]={0};
 uint32_t chassis=piloting?s->entity:0;
 if(chassis!=ml_expansion_chassis){
  ml_expansion_clear_arms();
  ml_expansion_chassis=chassis;
 }
 int active=piloting && !blocked && !ml_health_map_open() && ml_mouse_game_window();
 int reload=active && g_smoke_key_query && ((g_smoke_key_query(0x52)&0x8000) || exolab_pad_key(0x52));
 int reload_edge=reload && !ml_expansion_reload_down;
 ml_expansion_reload_down=reload;
 if(!chassis || !ml_turret_mount_children(mod,chassis,children)){
  ml_expansion_clear_arms();
  return;
 }
 HfFn_MagazineRounds rounds=hf_fn_MagazineRounds(mod);
 HfWeaponManager *weapons=hf_global_WeaponManager(mod);
 MlEnergyPower power={.size=sizeof power,.can_fire=1,.charge_time_multiplier=1.f};
 const MlEnergyApi *energy=mechlab_get_energy_api(ML_ENERGY_ABI);
 energy->get_power(s->entity,s->unit,&power);
 ml_expansion_charge_scale=power.charge_time_multiplier>0.f?power.charge_time_multiplier:1.f;
 float elapsed=ml_fire_elapsed(dt);
 float heat=0.f,purge=0.f;
 for(unsigned side=0;side<2;side++){
  MlExpansionArm *arm=&ml_expansion_arms[side];
  MlCombatOwner identity={0};
  const void *owner=children[side] && api->is_authority && api->is_authority(mod,children[side])==1?
   ml_combat_owner(mod,children[side],&identity):NULL;
  if(!owner){
   ml_piledriver_stop_reload(arm);
   *arm=(MlExpansionArm){0};
   continue;
  }
  int feed=ml_expansion_feed(identity.resource);
  if(arm->entity!=identity.entity || arm->unit!=identity.unit){
   ml_piledriver_stop_reload(arm);
   *arm=(MlExpansionArm){.entity=identity.entity,.unit=identity.unit,.feed=feed,.last_rounds=-1};
  }
  if(feed==MLA_TESLA_FEED && arm->purge_pending){
   purge+=ML_TESLA_FIRING_HEAT_PURGE;
   arm->purge_pending=0;
  }
  if(feed==MLA_PILEDRIVER_FEED && rounds && weapons){
   ml_piledriver_bank(mod,elapsed);
   const int count=rounds(weapons,arm->entity);
   if(ml_piledriver_strike_tick(mod,s,children,arm,side,count,elapsed))continue;
   const int reloading=arm->reload_remaining>0.f;
   if(!reloading){
    const float passive=ml_runtime_passives(s->entity,s->unit).reload_mul;
    arm->reload_tier=passive<.60f?2u:passive<.85f?1u:0u;
   }
   const float scale=ml_piledriver_reload_scale[arm->reload_tier];
   ml_expansion_howitzer_reload(mod,arm,owner,weapons,rounds,reload_edge,elapsed,scale);
   if(!reloading && arm->reload_remaining>0.f){
    ml_piledriver_clip(mod,arm,side,ML_PILE_RELOAD);
    arm->reload_voice=ml_piledriver_cue(mod,arm,s->unit,ML_PILE_RELOAD);
    ml_piledriver_send(mod,s->entity,arm->entity,side,ML_PILE_RELOAD,arm->reload_tier);
   }else if(reloading && arm->reload_remaining>0.f && arm->sampled_pose){
    ml_piledriver_pose(mod,arm,side,ML_PILE_RELOAD,ML_PILEDRIVER_RELOAD_SECONDS-arm->reload_remaining/scale);
   }else if(reloading && arm->reload_remaining<=0.f){
    const int loaded=rounds(weapons,arm->entity)==1;
    if(loaded)arm->reload_voice=0;
    else ml_piledriver_stop_reload(arm);
    ml_piledriver_clip(mod,arm,side,loaded?ML_PILE_IDLE:ML_PILE_FIRE);
    arm->last_rounds=loaded?1:0;
   }
   continue;
  }
  if(feed==MLA_HSG_FEED && rounds && weapons){
   if(arm->last_rounds<0)api->log(mod,"EXOLAB HSG: pilot ready hull=%u arm=%u side=%u",chassis,arm->entity,side);
   arm->hsg_side=side;
   hsg_tick(mod,s,arm,side,owner,weapons,rounds,reload_edge,elapsed);
   continue;
  }
  if(feed==MLA_AMC_FEED && rounds && weapons){
   ml_amc_tick(mod,s,arm,side,owner,weapons,rounds,reload_edge,elapsed);
   continue;
  }
  if(feed==MLA_HOWITZER_FEED)
   ml_expansion_howitzer_reload(mod,arm,owner,weapons,rounds,reload_edge,elapsed,
                                ml_runtime_passives(s->entity,s->unit).reload_mul);
  if(!ml_spray_uses_fuel(feed) && feed!=MLA_TESLA_FEED && feed!=MLA_RAIL_FEED)continue;
  int held=g_smoke_key_query && ((g_smoke_key_query(side?0x02:0x01)&0x8000) || exolab_pad_key(side?0x02:0x01));
  /* A stale HUD estimate must not inhibit resource accounting. Retain
     real modal and foreground interlocks, including charge cancellation. */
  const int weapon_active=piloting && !blocked && !ml_map_tab_armed && ml_mouse_game_window();
  arm->held=weapon_active && held;
  if(!held){
   arm->charge_seconds=0.f;
   arm->interlock=0;
  }
  if(!weapon_active){
   arm->interlock=1;
   continue;
  }
  if(ml_spray_uses_fuel(feed)){
   if(arm->held && !arm->interlock){
    float fuel=ML_CHEMICAL_FUEL_PER_SECOND*elapsed;
    if(s->fuel<=0.f || (fuel>0.f && !runtime->spend_fuel(s->entity,s->unit,fuel))){
     runtime->adjust(s->entity,s->unit,0.f,-s->fuel);
     arm->interlock=1;
    }
    runtime->get_snapshot(s->entity,s->unit,s);
    if(s->fuel<=0.f)arm->interlock=1;
    if(!arm->interlock && rounds && weapons){
     int32_t count=rounds(weapons,arm->entity);
     HfFn_AddMagazineRounds add=hf_fn_AddMagazineRounds(mod);
     if(add && count>=0 && count<1024)add(NULL,arm->entity,2047-count);
    }
   }
   continue;
  }
  if(!power.can_fire && held){
   if(!arm->interlock && feed==MLA_RAIL_FEED && arm->charge_seconds>0.f &&
      (s->flags&ML_FLAG_OVERHEAT) && !(s->flags&ML_FLAG_OVERHEAT_OVERRIDE))
    ml_expansion_rail_discharge(mod,arm,weapons,rounds);
   arm->interlock=1;
  }
  if(feed==MLA_RAIL_FEED && rounds && weapons && rounds(weapons,arm->entity)<=0)continue;
  if(!arm->held || arm->interlock)continue;
  arm->charge_seconds+=elapsed;
  if(feed==MLA_RAIL_FEED)heat+=elapsed*ML_RAIL_HEAT_PER_SECOND;
  else{
   const HfWeaponCharge *charge=hf_record(mod,identity.resource,HfWeaponCharge);
   const float full=(charge?charge->level_2:1.1f)*ml_expansion_charge_scale;
   float charging=full-(arm->charge_seconds-elapsed);
   if(charging<0.f)charging=0.f;
   if(charging>elapsed)charging=elapsed;
   heat+=charging*ML_TESLA_CHARGE_HEAT_PER_SECOND+(elapsed-charging)*ML_TESLA_HELD_HEAT_PER_SECOND;
  }
 }
 if(purge>0.f)runtime->adjust(s->entity,s->unit,-purge,0.f);
 if(heat>0.f)runtime->generate_heat(s->entity,s->unit,heat);
 if(heat<=0.f && purge<=0.f)return;
 runtime->get_snapshot(s->entity,s->unit,s);
 if(!(s->flags&ML_FLAG_OVERHEAT) || (s->flags&ML_FLAG_OVERHEAT_OVERRIDE))return;
 for(unsigned side=0;side<2;side++){
  MlExpansionArm *arm=&ml_expansion_arms[side];
  if(!arm->held || arm->interlock || (arm->feed!=MLA_TESLA_FEED && arm->feed!=MLA_RAIL_FEED))continue;
  if(arm->feed==MLA_RAIL_FEED && arm->charge_seconds>0.f)
   ml_expansion_rail_discharge(mod,arm,weapons,rounds);
  arm->interlock=1;
  ml_expansion_release_trigger(weapons,arm->entity);
 }
}

static void ml_expansion_runtime_init(HfMod *mod){
 amc_sight_init(mod);
 hf_hook_WeaponDataRecord(mod,ml_amc_weapon_data,&ml_amc_native_data,0);
 if(ML_ENABLE_TESLA)ml_tesla_muzzle_trial_init(mod);
 int charge=hf_hook_WeaponChargeUpdate(mod,ml_expansion_charge_update,&ml_native_charge_update,0);
 int release=hf_hook_ChargeRelease(mod,ml_expansion_charge_release,&ml_native_charge_release,0);
 if(ML_ENABLE_TESLA){
  int fire=hf_hook_GenericFire(mod,ml_tesla_fire,&ml_native_tesla_fire,0);
  HF_API(mod)->log(mod,"EXOLAB TESLA: native ARC-3 fire observer hook=%d",fire);
 }
 int weapon=hf_hook_WeaponUpdate(mod,ml_expansion_weapon_update,&ml_native_weapon_update,0);
 int scales=hf_hook_WeaponChargeRecord(mod,ml_expansion_charge_record,&ml_native_charge_record,0);
 HF_API(mod)->log(mod,"EXOLAB WEAPON CONTROLS: charge=%d release=%d weapon=%d scale=%d",charge,release,weapon,scales);
}
#endif
