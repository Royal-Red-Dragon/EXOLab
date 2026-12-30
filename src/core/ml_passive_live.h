#ifndef EXOLAB_ML_PASSIVE_LIVE_H
#define EXOLAB_ML_PASSIVE_LIVE_H

typedef struct MlLiveArms {
 uint32_t chassis,unit,arms[2];
 MlPassiveRule rule;
} MlLiveArms;
static MlLiveArms ml_live_arms;
static HfFn_EntityDescriptor ml_passive_descriptor;
static HfFn_MagazineRounds ml_foundry_rounds;
static HfFn_MagazineCapacity ml_foundry_capacity;
static HfFn_AddMagazineRounds ml_foundry_add;
static HfFn_StartReload ml_reload_next;
static HfFn_StartAbility ml_reload_ability_next;
static HfFn_WeaponReloadRecord ml_reload_record;
static _Thread_local uint32_t ml_reloading_weapon,ml_reloading_ability;
static _Thread_local float ml_reloading_speed;
static float ml_pilot_heal_timer,ml_foundry_timer;
static struct MlFoundryEntry {uint32_t chassis,unit,weapon;int active;} ml_foundry[192];

static int ml_passive_live_arm(uint32_t entity){
 return entity && (entity==ml_live_arms.arms[0] || entity==ml_live_arms.arms[1]);
}
static int ml_passive_owned_entity(HfMod *mod,uint32_t entity){
 if(!entity || entity==UINT32_MAX || !ml_passive_descriptor)return 0;
 struct {uint64_t resource;uint32_t entity,unit,network,authority;} d;
 const void *address=ml_passive_descriptor(entity);
 return address && HF_API(mod)->read((uintptr_t)address,&d,sizeof d)==0 && d.entity==entity && (d.authority&1u);
}
static void ml_passive_mounts(HfMod *mod,const MlSnapshot *pilot){
 ml_live_arms=(MlLiveArms){.chassis=pilot->entity,.unit=pilot->unit};
 ml_live_arms.rule=ml_runtime_passives(pilot->entity,pilot->unit);
 if(!ml_live_arms.rule.micro_foundry && ml_live_arms.rule.reload_mul==1.f &&
    ml_live_arms.rule.weapon_damage_mul==1.f)return;
 HfMountManager *manager=hf_global_MountManager(mod);
 const HfApi *api=HF_API(mod);
 uint32_t index;
 uintptr_t rows;
 if(!manager || !exolab_component_index(api,(uintptr_t)manager+0x20,pilot->entity,&index) ||
    api->read((uintptr_t)&manager->records,&rows,sizeof rows) || !rows ||
    api->read(rows+24ull*index,ml_live_arms.arms,sizeof ml_live_arms.arms)){
  ml_live_arms.arms[0]=ml_live_arms.arms[1]=0;
  return;
 }
 for(int i=0;i<2;i++)if(!ml_passive_owned_entity(mod,ml_live_arms.arms[i]))ml_live_arms.arms[i]=0;
}
#include "ml_precision.h"
static void ml_passive_damage(HfMod *mod,HfDamagePreEvent *event,void *user){
 (void)user;
 if(!event || event->cancel || event->damage.amount<=0)return;
 HfDamageEvent *hit=&event->damage;
 float factor=1.f;
 if(hit->kind==4 && hit->target==ml_live_arms.chassis)factor*=ml_live_arms.rule.blast_mul;
 const HfApi *api=HF_API(mod);
 uint32_t weapon=0;
 if(api->entity_of_network && hit->dealer!=0x7fffu && hit->dealer!=UINT32_MAX)
  weapon=api->entity_of_network(mod,hit->dealer);
 if(weapon && (hit->kind==0 || hit->kind==1 || hit->kind==4)){
  MlTurretEntity source;
  const int feed=ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),weapon,&source)?
   ml_expansion_feed(source.resource):0;
  precision_apply(mod,hit,weapon,feed);
  if((feed==MLA_HOWITZER_FEED && hit->kind!=4) || (feed==MLA_PILEDRIVER_FEED && hit->kind==4)){
   for(unsigned i=0;i<sizeof ml_turret_chassis/sizeof *ml_turret_chassis;i++){
    uint32_t entity=ml_turret_chassis[i].entity,children[5];
    if(!entity || !ml_turret_mount_children(mod,entity,children) ||
       (children[0]!=weapon && children[1]!=weapon))continue;
    if(hit->target==entity || hit->target==children[0] || hit->target==children[1]){
     event->cancel=1;
     return;
    }
    break;
   }
  }
 }
 if(ml_live_arms.rule.weapon_damage_mul>0.f && ml_passive_live_arm(weapon))
  factor*=ml_live_arms.rule.weapon_damage_mul;
 factor*=ml_guillotine_damage_factor(weapon,hit->kind);
 if(factor!=1.f && hit->amount<1000000)hit->amount=(int32_t)(hit->amount*factor+.5f);
}
static unsigned ml_reload_trace_count;
static uint64_t ml_trace_resource(uint32_t entity){
 HfFn_EntityDescriptor describe=ml_passive_descriptor;
 const void *descriptor=entity && entity!=UINT32_MAX && describe?describe(entity):NULL;
 uint64_t resource=0;
 if(descriptor)HF_API(g_mod)->read((uintptr_t)descriptor,&resource,sizeof resource);
 return resource;
}
static int ml_trace_flak(uint64_t resource){
 const MlArsenalDef *l=ml_arsenal_find(ML_W_BREAKTHROUGH_FLAK_L);
 const MlArsenalDef *r=ml_arsenal_find(ML_W_BREAKTHROUGH_FLAK_R);
 return resource && (resource==MLA_BREAKTHROUGH_FLAK_R ||
                     (l && l->entity==resource) || (r && r->entity==resource));
}
static int ml_flak_native_diagnostic;
static uint32_t ml_flak_reload_ability(uint32_t weapon){
 void *descriptor=ml_passive_descriptor?ml_passive_descriptor(weapon):NULL;
 const HfWeaponReload *record=descriptor && ml_reload_record?ml_reload_record(descriptor):NULL;
 uint32_t ability=0;
 if(record)HF_API(g_mod)->read((uintptr_t)&record->ability,&ability,4);
 return ability;
}
static void ml_log_native_call(const char *event,uint32_t entity,uint64_t resource,
                               uint32_t value,uint32_t mode,uintptr_t caller){
 const HfApi *api=HF_API(g_mod);
 size_t size=0;
 uintptr_t base=api->module_base("game.dll",&size);
 uintptr_t offset=base && caller>=base && caller-base<size?caller-base:0;
 api->log(g_mod,"EXOLAB NATIVE TRACE: %s entity=%u resource=%016llx value=%u mode=%u game_rva=%llx",
           event,entity,(unsigned long long)resource,value,mode,(unsigned long long)offset);
}
static uint64_t ml_passive_start_ability(void *abilities,uint32_t entity,uint32_t ability,
                                         uint32_t mode,float speed,uint64_t s6,uint64_t s7){
 if(ml_reload_trace_count<48u && (ability==2838u ||
    (g_smoke_key_query && (g_smoke_key_query(0x52)&0x8000)))){
  uint64_t resource=ml_trace_resource(entity);
  if(ml_trace_flak(resource) || (entity && entity==ml_coop_last_pilot.entity)){
   ++ml_reload_trace_count;
   ml_log_native_call(ability==2838u?"flak_reload_ability":"reload_input_ability",
                      entity,resource,ability,mode,
                      (uintptr_t)__builtin_return_address(0));
  }
 }
 if(entity==ml_reloading_weapon && ability==ml_reloading_ability && speed>0.f && speed<100.f)
  speed*=ml_reloading_speed;
 return ml_reload_ability_next(abilities,entity,ability,mode,speed,s6,s7);
}
static int ml_flak_native_reload_blocked(HfMod *mod,uint32_t weapon);
static int ml_howitzer_native_reload_blocked(uint32_t weapon);
static void ml_passive_start_reload(void *reloads,uint32_t weapon,uint8_t force){
 if(ml_reload_trace_count<48u){
  uint64_t resource=ml_trace_resource(weapon);
  if(ml_trace_flak(resource)){
   ++ml_reload_trace_count;
   ml_log_native_call("start_reload",weapon,resource,ml_flak_reload_ability(weapon),force,
                      (uintptr_t)__builtin_return_address(0));
  }
 }
 if(ml_howitzer_native_reload_blocked(weapon) || ml_flak_native_reload_blocked(g_mod,weapon))return;
 if(ml_reload_ability_next && ml_passive_live_arm(weapon) && ml_live_arms.rule.reload_mul<1.f){
  void *d=ml_passive_descriptor(weapon);
  const HfWeaponReload *r=d?ml_reload_record(d):0;
  if(r && r->ability){
   uint32_t old_weapon=ml_reloading_weapon,old_ability=ml_reloading_ability;
   float old_speed=ml_reloading_speed;
   ml_reloading_weapon=weapon;ml_reloading_ability=r->ability;
   ml_reloading_speed=1.f/ml_live_arms.rule.reload_mul;
   ml_reload_next(reloads,weapon,force);
   ml_reloading_weapon=old_weapon;ml_reloading_ability=old_ability;ml_reloading_speed=old_speed;
   return;
  }
 }
 ml_reload_next(reloads,weapon,force);
}
static HfFn_ReloadMagazine ml_native_reload_magazine;
static void ml_flak_magazine_guard(uint64_t unused,uint32_t weapon,uint32_t r8,uint8_t r9){
 if(ml_reload_trace_count<48u){
  uint64_t resource=ml_trace_resource(weapon);
  if(ml_trace_flak(resource)){
   ++ml_reload_trace_count;
   ml_log_native_call("reload_magazine",weapon,resource,r8,r9,
                      (uintptr_t)__builtin_return_address(0));
  }
 }
 if(!ml_howitzer_native_reload_blocked(weapon) && !ml_flak_native_reload_blocked(g_mod,weapon))
  ml_native_reload_magazine(unused,weapon,r8,r9);
}
static void ml_passive_live_init(HfMod *mod){
 ml_passive_descriptor=hf_fn_EntityDescriptor(mod);
 ml_foundry_rounds=hf_fn_MagazineRounds(mod);
 ml_foundry_capacity=hf_fn_MagazineCapacity(mod);
 ml_foundry_add=hf_fn_AddMagazineRounds(mod);
 ml_reload_record=hf_fn_WeaponReloadRecord(mod);
 if(ml_reload_record && ml_passive_descriptor)
  hf_hook_StartAbility(mod,ml_passive_start_ability,&ml_reload_ability_next,0);
 int magazine_rc=hf_hook_ReloadMagazine(mod,ml_flak_magazine_guard,&ml_native_reload_magazine,0);
 int rc=hf_hook_StartReload(mod,ml_passive_start_reload,&ml_reload_next,0);
 ml_flak_native_diagnostic=!rc && !magazine_rc && ml_reload_next && ml_native_reload_magazine;
 HF_API(mod)->log(mod,"EXOLAB FLAK NATIVE: solo diagnostic=%d start_hook=%d magazine_hook=%d",
                  ml_flak_native_diagnostic,rc,magazine_rc);
 if(rc)HF_API(mod)->log(mod,"EXOLAB FLAK: native reload guard unavailable status=%d",rc);
}
int exolab_howitzer_reserve(HfMod *,uint32_t,unsigned *,unsigned *);
int exolab_howitzer_restock(HfMod *,uint32_t,unsigned);
static void ml_foundry_service(HfMod *mod){
 HfWeaponManager *manager=hf_global_WeaponManager(mod);
 if(!manager || !ml_foundry_rounds || !ml_foundry_capacity || !ml_foundry_add)return;
 for(int slot=0;slot<2;slot++){
  uint32_t weapon=ml_live_arms.arms[slot];
  MlTurretEntity identity;
  if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),weapon,&identity) ||
     ml_plasma_resource(identity.resource))continue;
  int rounds=ml_foundry_rounds(manager,weapon),cap=ml_foundry_capacity(NULL,weapon);
  unsigned reserve=0,reserve_cap=0;
  int howitzer=exolab_howitzer_reserve(mod,weapon,&reserve,&reserve_cap);
  if(rounds<0 || rounds>cap || (!howitzer && (cap<10 || cap>2047)))continue;
  int ammo=rounds+(int)reserve;
  int target=howitzer?(int)((reserve_cap+9u)/10u):cap/10;
  struct MlFoundryEntry *entry=0,*free_entry=0;
  for(unsigned i=0;i<sizeof ml_foundry/sizeof ml_foundry[0];i++){
   struct MlFoundryEntry *e=&ml_foundry[i];
   if(e->weapon==weapon && e->chassis==ml_live_arms.chassis && e->unit==ml_live_arms.unit){entry=e;break;}
   if(!e->weapon && !free_entry)free_entry=e;
  }
  if(!entry && !ammo && free_entry){
   entry=free_entry;
   *entry=(struct MlFoundryEntry){ml_live_arms.chassis,ml_live_arms.unit,weapon,1};
  }
  if(!entry)continue;
  if(!ammo)entry->active=1;
  if(ammo>=target)entry->active=0;
  if(entry->active){
   if(howitzer)exolab_howitzer_restock(mod,weapon,1);
   else ml_foundry_add(NULL,weapon,1);
  }
 }
}
static void ml_passive_live_reset(void){
 ml_live_arms=(MlLiveArms){0};
 ml_pilot_heal_timer=ml_foundry_timer=0.f;
 for(unsigned i=0;i<sizeof ml_foundry/sizeof ml_foundry[0];i++)ml_foundry[i]=(struct MlFoundryEntry){0};
}
static void ml_passive_live_tick(HfMod *mod,float dt,int piloting,const MlSnapshot *pilot){
 if(!piloting){
  ml_live_arms=(MlLiveArms){0};ml_pilot_heal_timer=ml_foundry_timer=0.f;
  return;
 }
 if(ml_live_arms.unit!=pilot->unit || ml_live_arms.chassis!=pilot->entity)
  ml_pilot_heal_timer=ml_foundry_timer=0.f;
 ml_passive_mounts(mod,pilot);
 if(!(dt>0.f && dt<=.3f))return;
 if(ml_live_arms.rule.pilot_heal){
  ml_pilot_heal_timer+=dt;
  if(ml_pilot_heal_timer>=1.f){
   ml_pilot_heal_timer-=1.f;
   if(HF_API(mod)->heal)HF_API(mod)->heal(mod,1.f);
  }
 }
 if(ml_live_arms.rule.micro_foundry){
  ml_foundry_timer+=dt;
  if(ml_foundry_timer>=5.f){ml_foundry_timer-=5.f;ml_foundry_service(mod);}
 }
}

/* Optional native Support Utility consumer. Reactor cooldowns apply first. */
ML_EXPORT float exolab_support_cooldown_multiplier(uint32_t entity,uint32_t unit){
 MlPassiveRule rule=ml_runtime_passives(entity,unit);
 return ml_runtime_utility_cooldown(entity,unit)*rule.utility_cooldown_mul;
}

#endif
