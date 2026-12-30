#ifndef EXOLAB_ML_COMBAT_HUD_DATA_H
#define EXOLAB_ML_COMBAT_HUD_DATA_H

enum {ML_HUD_ZONES=38, ML_HUD_REGIONS=ML_HUD_ZONES*3};
typedef struct MlHudHp {uint32_t current,maximum;} MlHudHp;
typedef struct MlHudRegion {MlHudHp hp;uint32_t name,index,owner;} MlHudRegion;
typedef struct MlHudArm {
 MlHudHp hp,ammo;
 uint32_t present,spare,reserve_kind,reserve_only,feed_capacity,lost,reload_seconds,frame_heat,energy_state;
 uint32_t ammo_replica,defensive,reserve_unknown;
 char designation[32];
} MlHudArm;
typedef struct MlCombatHud {
 uint32_t unit,frame,count;
 char name[64];
 MlHudHp hull;
 MlHudArm arms[2];
 MlHudRegion regions[ML_HUD_REGIONS];
} MlCombatHud;
enum {ML_COMBAT_HUD_WORDS=sizeof(MlCombatHud)/sizeof(uint32_t)};
static uint32_t ml_combat_sequence,ml_combat_words[ML_COMBAT_HUD_WORDS];
static uint32_t ml_combat_sampled_unit;
static float ml_combat_poll;
static uint32_t ml_combat_ammo_ready,ml_combat_ammo_reported_unit,ml_combat_ammo_reported_mask;
extern uint64_t exolab_scout_chassis(void);
extern uint64_t soldier_mechlab_chassis(void);
extern uint64_t exolab_assault_chassis(void);

typedef struct MlCombatOwner {uint64_t resource;uint32_t entity,unit;} MlCombatOwner;
static const void *ml_combat_owner(HfMod *mod,uint32_t entity,MlCombatOwner *out){
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(mod);
 const void *descriptor=entity && entity!=UINT32_MAX && lookup?lookup(entity):0;
 return descriptor && !HF_API(mod)->read((uintptr_t)descriptor,out,sizeof *out) &&
        out->entity==entity && out->resource?descriptor:0;
}
static MlHudHp ml_combat_hp(int32_t value,int32_t maximum){
 if(maximum<=0 || maximum>1000000 || value>maximum || value< -1000000)return (MlHudHp){0};
 return (MlHudHp){value<0?0u:(uint32_t)value,(uint32_t)maximum};
}
static MlHudHp ml_combat_health(HfMod *mod,HfHealthManager *manager,const void *owner,
                                MlCombatOwner identity,MlCombatHud *hud,unsigned source){
 const HfApi *api=HF_API(mod);
 uint32_t index,count;
 uintptr_t descriptors,records,ext,descriptor;
 MlCombatOwner indexed;
 if(!manager || !owner ||
    !exolab_component_index(api,(uintptr_t)manager+0x1030,identity.entity,&index) ||
    api->read((uintptr_t)&manager->count,&count,sizeof count) || index>=count ||
    api->read((uintptr_t)&manager->descriptors,&descriptors,sizeof descriptors) || !descriptors ||
    api->read(descriptors+8ull*index,&descriptor,8) || !descriptor ||
    api->read(descriptor,&indexed,sizeof indexed) || indexed.entity!=identity.entity ||
    indexed.resource!=identity.resource || indexed.unit!=identity.unit ||
    api->read((uintptr_t)&manager->records,&records,8) || !records ||
    api->read((uintptr_t)&manager->ext,&ext,8) || !ext)return (MlHudHp){0};
 uintptr_t row=records+0x1b8ull*index;
 int32_t current,maximum,points[ML_HUD_ZONES];
 if(api->read(row+0x14,&current,4) || api->read(ext+0x1cull*index+0x14,&maximum,4))
  return (MlHudHp){0};
 MlHudHp total=ml_combat_hp(current,maximum);
 if(!total.maximum || api->read(row+0xf8,points,sizeof points))return total;
 HfFn_HealthSettings settings=hf_fn_HealthSettings(mod);
 uintptr_t config=settings?(uintptr_t)settings((void*)owner):0;
 if(!config)config=(uintptr_t)hf_record(mod,identity.resource,HfHealth);
 if(!config)return total;
 for(unsigned i=0;i<ML_HUD_ZONES && hud->count<ML_HUD_REGIONS;i++){
  uintptr_t zone=config+0x208u+0x228u*i;
  uint32_t name=0;int32_t limit=0;
  if(api->read(zone+0x60,&name,4) || api->read(zone+0xe8,&limit,4))break;
  if((source<10 && (!name || name==0x657ffa09u || name==0x2be9516eu)) || limit<=0 || limit>1000000)continue;
  hud->regions[hud->count++]=(MlHudRegion){
   .hp=ml_combat_hp(points[i],limit),.name=name,.index=i,.owner=source};
 }
 return total;
}

static const char *ml_combat_weapon_id(uint64_t resource,unsigned side){
 if(!resource)return NULL;
 for(int i=0;i<MLA_COUNT;i++)
  if(ml_arsenal[i].entity==resource || ml_energy_legacy[i]==resource)return ml_arsenal[i].id;
 for(int i=0;i<ml_external_count;i++)
  if(ml_external[i].ready && ml_external[i].entity==resource)return ml_external[i].id;
 /* A stock mount can remain active before its private replacement is ready. */
 for(int i=0;i<MLA_COUNT;i++)
  if(ml_arsenal[i].base==resource && !ml_arsenal[i].compatriot &&
     ml_arsenal[i].position==(side?ML_W_POSITION_RIGHT:ML_W_POSITION_LEFT))return ml_arsenal[i].id;
 return NULL;
}

static void ml_combat_weapon_designation(MlHudArm *arm,uint64_t resource,unsigned side){
 const char *id=ml_combat_weapon_id(resource,side);
 for(int i=0;id && i<g_equip_count;i++){
  const MlEquipment *item=&g_equip[i];
  if(!ml_equal(item->id,id))continue;
  if(item->designation[0]){
   ml_copy(arm->designation,sizeof arm->designation,item->designation);
   return;
  }
  /* Pre-existing equipment packs put the designation first in the title. */
  unsigned length=0,letter=0,digit=0;
  for(;length<sizeof arm->designation && item->name[length] && item->name[length]!=' ';length++){
   char c=item->name[length];
   if((c>='A' && c<='Z')||(c>='a' && c<='z'))letter=1;
   else if(c>='0' && c<='9')digit=1;
   else if(c!='-' && c!='/')return;
  }
  if(letter && digit && length<sizeof arm->designation){
   __builtin_memcpy(arm->designation,item->name,length);
   arm->designation[length]=0;
  }
  return;
 }
}

#include "ml_flak_feed.h"

static unsigned ml_expansion_reload_seconds(uint32_t weapon);

/* The magazine count replicates, but ship-side capacity edits are local
 * to the machine that prepared the loadout. Rebuild the display capacity
 * from the deployed profile only when it matches the actual mounted arm. */
static int32_t ml_combat_deployed_capacity(HfMod *mod,MlCombatOwner weapon,
                                          const MlProfile *profile,unsigned side,float ammo_mul){
 const char *choice=profile->item_ids[side];
 const MlArsenalDef *definition=ml_arsenal_find(choice);
 if(definition){
  if(!definition->ready || weapon.resource!=definition->entity ||
     ml_single_round_reload(definition->ammo_type) || definition->ammo_type==MLA_ROUNDS_FEED)return 0;
 }else{
  const struct MlExternalWeapon *external=NULL;
  for(unsigned i=0;i<ml_external_count;i++)
   if(ml_external[i].ready && ml_external[i].entity==weapon.resource &&
      ml_external[i].kind==ML_W_FEED_MAGAZINE && ml_equal(ml_external[i].id,choice)){
    external=&ml_external[i];
    break;
   }
  if(!external)return 0;
  mod=external->owner;
 }
 const HfField field=HF_FIELD(WeaponMagazine,capacity);
 double base=0;
 if(!ml_native_ledger(weapon.resource,field,&base,NULL)){
  const HfWeaponMagazine *record=hf_record(mod,weapon.resource,HfWeaponMagazine);
  uint32_t capacity=0;
  if(!record || HF_API(mod)->read((uintptr_t)&record->capacity,&capacity,sizeof capacity))return 0;
  base=capacity;
 }
 return ml_deployed_magazine_capacity(base,ammo_mul);
}

static const char *hsg_label(uint32_t);
static void ml_combat_arm(HfMod *mod,HfHealthManager *health,MlCombatHud *hud,
                          uint32_t weapon,unsigned side,const MlProfile *borrowed,float ammo_mul,
                          uint32_t *native_capacity){
 MlHudArm *arm=&hud->arms[side];
 MlCombatOwner identity;
 const void *entry=ml_combat_owner(mod,weapon,&identity);
 if(!entry)return;
 arm->present=1;
 ml_combat_weapon_designation(arm,identity.resource,side);
 arm->hp=ml_combat_health(mod,health,entry,identity,hud,side+1);
 const MlArsenalDef *definition=ml_arsenal_find(ml_combat_weapon_id(identity.resource,side));
 if(definition && definition->ammo_type==MLA_DEFENSIVE){
  arm->defensive=1;
  return;
 }
 int expansion=ml_expansion_feed(identity.resource);
 if(expansion==MLA_HSG_FEED)ml_copy(arm->designation,sizeof arm->designation,hsg_label(weapon));
 if(expansion==MLA_TESLA_FEED || ml_spray_uses_fuel(expansion)){
  arm->frame_heat=ml_spray_uses_fuel(expansion)?2u:1u;
  arm->energy_state=ml_expansion_hud_status(weapon);
  return;
 }
 arm->frame_heat=ml_energy_arm_type(identity.resource)!=0;
 if(arm->frame_heat){
  arm->energy_state=ml_guillotine_status(weapon);
  return;
 }
 const HfApi *api=HF_API(mod);
 HfWeaponManager *weapons=hf_global_WeaponManager(mod);
 HfWeaponMagazines *magazines=hf_global_WeaponMagazines(mod);
 HfFn_MagazineRounds rounds=hf_fn_MagazineRounds(mod);
 HfFn_MagazineCapacity maximum=hf_fn_MagazineCapacity(mod);
 HfFn_OwnSpareAmmo spare=hf_fn_OwnSpareAmmo(mod);
 HfFn_WeaponMagazineRecord magazine_record=hf_fn_WeaponMagazineRecord(mod);
 HfFn_WeaponRoundsRecord rounds_record=hf_fn_WeaponRoundsRecord(mod);
 const HfWeaponMagazine *mag=magazine_record?magazine_record((void*)entry):
                              hf_record(mod,identity.resource,HfWeaponMagazine);
 const HfWeaponRounds *feed=rounds_record?rounds_record((void*)entry):
                              hf_record(mod,identity.resource,HfWeaponRounds);
 if(!mag)mag=hf_record(mod,identity.resource,HfWeaponMagazine);
 uint32_t magazine_rules[3]={0},feed_rules[4]={0},index;
 if(mag)api->read((uintptr_t)&mag->starting_magazines,magazine_rules,sizeof magazine_rules);
 if(feed)api->read((uintptr_t)&feed->spare_rounds,feed_rules,sizeof feed_rules);
 int magazine_reserve=magazine_rules[0] || magazine_rules[1] || magazine_rules[2];
 int round_reserve=feed_rules[0] || feed_rules[1] || feed_rules[3];
 int have_magazine=magazines && exolab_component_index(api,(uintptr_t)&magazines->hash,weapon,&index);
 int32_t deployed_capacity=0;
 if(borrowed && have_magazine)
  deployed_capacity=ml_combat_deployed_capacity(mod,identity,borrowed,side,ammo_mul);
 if(have_magazine){
  int32_t capacity=maximum?maximum(NULL,weapon):0;
  int32_t loaded=weapons && rounds?rounds(weapons,weapon):-1;
  if(loaded>=0){
   MlHudHp native=ml_combat_hp(loaded,capacity);
   *native_capacity=native.maximum;
   arm->ammo=ml_combat_hp(loaded,deployed_capacity?deployed_capacity:capacity);
   arm->ammo_replica=arm->ammo.maximum && arm->ammo.maximum!=(uint32_t)capacity;
   if(!arm->ammo.maximum)arm->ammo=native;
  }
  if(!arm->ammo.maximum && (borrowed || ml_coop_role==HF_SESSION_JOINER)){
   uintptr_t live=0,owners=0,row_owner=0;
   int32_t replicated=-1;
   int32_t limit=deployed_capacity?deployed_capacity:capacity;
   if(limit<=0 && mag)api->read((uintptr_t)&mag->capacity,&limit,sizeof limit);
   if(limit>0 && limit<=1000000 &&
      !api->read((uintptr_t)&magazines->descriptors,&owners,sizeof owners) && owners &&
      !api->read(owners+8ull*index,&row_owner,sizeof row_owner) && row_owner==(uintptr_t)entry &&
      !api->read((uintptr_t)&magazines->live,&live,sizeof live) && live &&
      !api->read(live+12ull*index+4,&replicated,sizeof replicated) && replicated>=0){
    arm->ammo=ml_combat_hp(replicated,limit);
    arm->ammo_replica=arm->ammo.maximum!=0;
   }
  }
 }
 if(expansion==MLA_RAIL_FEED){
  arm->frame_heat=3u;
  arm->energy_state=ml_expansion_hud_status(weapon);
 }
 if(ml_single_round_reload(expansion))arm->reload_seconds=ml_expansion_reload_seconds(weapon);
 arm->reserve_unknown=magazine_reserve || round_reserve || ml_single_round_reload(expansion);
 if(magazine_reserve || round_reserve){
  uint32_t count=weapons && spare?spare(weapons,weapon):UINT32_MAX;
  if(count>=1000000u && magazine_reserve && have_magazine){
   uintptr_t live=0;
   if(!api->read((uintptr_t)&magazines->live,&live,sizeof live) && live)
    api->read(live+12u*index,&count,sizeof count);
  }
  if(count<1000000u){
   arm->reserve_unknown=0;
   arm->spare=count;
   arm->reserve_kind=magazine_reserve && !ml_single_round_reload(expansion)?1u:2u;
   arm->reserve_only=!have_magazine && !arm->ammo.maximum;
  }
 }
 ml_flak_feed_sample(mod,entry,identity,feed,arm);
}
/* The aiming tick and publisher both run on the game thread. */
static MlHudArm rt_ammo[2];
static uint32_t ml_reticle_hull,ml_reticle_lost[2];
static void ml_combat_publish(const MlCombatHud *hud){
 ml_reticle_hull=hud->unit;
 __builtin_memcpy(rt_ammo,hud->arms,sizeof rt_ammo);
 for(unsigned side=0;side<2;side++)ml_reticle_lost[side]=hud->arms[side].lost;
 uint32_t words[ML_COMBAT_HUD_WORDS];
 __builtin_memcpy(words,hud,sizeof words);
 __atomic_add_fetch(&ml_combat_sequence,1u,__ATOMIC_SEQ_CST);
 for(unsigned i=0;i<ML_COMBAT_HUD_WORDS;i++)
  __atomic_store_n(&ml_combat_words[i],words[i],__ATOMIC_RELAXED);
 __atomic_add_fetch(&ml_combat_sequence,1u,__ATOMIC_SEQ_CST);
}
static int ml_combat_snapshot(MlCombatHud *hud){
 uint32_t words[ML_COMBAT_HUD_WORDS];
 uint32_t before=__atomic_load_n(&ml_combat_sequence,__ATOMIC_ACQUIRE);
 if(before&1u)return 0;
 for(unsigned i=0;i<ML_COMBAT_HUD_WORDS;i++)
  words[i]=__atomic_load_n(&ml_combat_words[i],__ATOMIC_RELAXED);
 __atomic_thread_fence(__ATOMIC_ACQUIRE);
 if(before!=__atomic_load_n(&ml_combat_sequence,__ATOMIC_RELAXED))return 0;
 __builtin_memcpy(hud,words,sizeof words);
 return hud->unit!=0;
}
static uint32_t ml_combat_killed[128],ml_combat_kill_next,ml_combat_arm_unit;
static struct {uint32_t entity,lost;char designation[32];} ml_combat_last_arms[2];
static void ml_combat_kill(HfMod *mod,const HfKillEvent *event,void *user){
 (void)mod;(void)user;
 if(event && event->victim && event->victim!=UINT32_MAX)
  ml_combat_killed[ml_combat_kill_next++%128u]=event->victim;
}
static void ml_combat_kill_reset(void){
 __builtin_memset(ml_combat_killed,0,sizeof ml_combat_killed);
 __builtin_memset(ml_combat_last_arms,0,sizeof ml_combat_last_arms);
 ml_combat_arm_unit=ml_combat_kill_next=0;
}
static void ml_combat_arm_lost(MlHudArm *arm,uint32_t entity,unsigned side){
 if(entity && arm->present){
  if(entity!=ml_combat_last_arms[side].entity)ml_combat_last_arms[side].lost=0;
  ml_combat_last_arms[side].entity=entity;
  ml_copy(ml_combat_last_arms[side].designation,sizeof ml_combat_last_arms[side].designation,
          arm->designation);
 }
 if(!entity)entity=ml_combat_last_arms[side].entity;
 if(!entity)return;
 arm->lost=(arm->hp.maximum && !arm->hp.current) ||
           (entity==ml_combat_last_arms[side].entity && ml_combat_last_arms[side].lost);
 for(unsigned i=0;i<128 && !arm->lost;i++)arm->lost=ml_combat_killed[i]==entity;
 if(arm->lost && entity==ml_combat_last_arms[side].entity)ml_combat_last_arms[side].lost=1;
 if(arm->lost && !arm->designation[0] && entity==ml_combat_last_arms[side].entity)
  ml_copy(arm->designation,sizeof arm->designation,ml_combat_last_arms[side].designation);
}

#include "ml_spare_magazines.h"
static void ml_combat_sample(HfMod *mod,const MlSnapshot *pilot,int active,float dt){
 if(!active){
  ml_combat_sampled_unit=ml_combat_ammo_reported_unit=ml_combat_ammo_ready=0;
  ml_combat_poll=0.f;
  return;
 }
 ml_combat_poll-=dt;
 if(pilot->unit==ml_combat_sampled_unit && ml_combat_poll>0.f)return;
 ml_combat_sampled_unit=pilot->unit;
 ml_combat_poll=.05f;
 MlCombatHud hud={0};
 uint32_t arm_entities[2]={0};
 const MlProfile *borrowed=NULL;
 MlCombatOwner identity;
 const void *descriptor=ml_combat_owner(mod,pilot->entity,&identity);
 if(descriptor && identity.unit==pilot->unit){
  hud.frame=exolab_chassis_frame(identity.resource);
  if(hud.frame){
   const HfApi *api=HF_API(mod);
   HfHealthManager *health=hf_global_HealthManager(mod);
   hud.unit=pilot->unit;
   if(ml_combat_arm_unit!=hud.unit){
    ml_combat_arm_unit=hud.unit;
    __builtin_memset(ml_combat_last_arms,0,sizeof ml_combat_last_arms);
   }
   const MlProfile *deployed=ml_coop_chassis_profile(identity.resource);
   borrowed=ml_coop_role!=HF_SESSION_SOLO &&
      exolab_chassis_slot(identity.resource)!=exolab_local_deploy_slot()?deployed:NULL;
   const float ammo_mul=borrowed?ml_native_profile_passives(borrowed).ammo_mul:1.f;
   unsigned mags=ml_spare_allowance(deployed,hud.frame);
   ml_copy(hud.name,sizeof hud.name,exolab_frame_label(hud.frame));
   if(deployed && deployed->name[0]){
    ml_cat(hud.name,sizeof hud.name," / ");
    ml_cat(hud.name,sizeof hud.name,deployed->name);
   }
   hud.hull=ml_combat_health(mod,health,descriptor,identity,&hud,0);
   HfMountManager *mounts=hf_global_MountManager(mod);
   uint32_t index,children[2];
   uintptr_t rows;
   if(mounts && exolab_component_index(api,(uintptr_t)mounts+0x20,pilot->entity,&index) &&
      !api->read((uintptr_t)&mounts->records,&rows,8) && rows &&
      !api->read(rows+24ull*index,children,sizeof children))
    for(unsigned i=0;i<2;i++){
     uint32_t arm=children[i]==UINT32_MAX?0:children[i];
     arm_entities[i]=arm;
     uint32_t native_capacity=0;
     MlHudArm *display=&hud.arms[i];
     ml_combat_arm(mod,health,&hud,arm,i,borrowed,ammo_mul,&native_capacity);
     ml_combat_arm_lost(display,arm,i);
     const uint32_t display_capacity=display->ammo.maximum;
     if(display->ammo_replica)display->ammo.maximum=native_capacity;
     ml_spare_sample(mod,pilot->entity,i,arm,display,mags);
     display->ammo.maximum=display_capacity;
    }
  }
 }
 unsigned ready=0;
 for(unsigned i=0;i<2;i++){
  const MlHudArm *arm=&hud.arms[i];
  if(arm->lost || (arm->present && (arm->ammo.maximum || arm->reserve_only || arm->defensive ||
                     arm->frame_heat==1u || arm->frame_heat==2u)))ready|=1u<<i;
 }
 ml_combat_ammo_ready=ready==3u;
 if(ml_coop_role==HF_SESSION_JOINER &&
    (ml_combat_ammo_reported_unit!=pilot->unit || ml_combat_ammo_reported_mask!=ready)){
  ml_combat_ammo_reported_unit=pilot->unit;
  ml_combat_ammo_reported_mask=ready;
  HF_API(mod)->log(mod,"EXOLAB AMMO: client hull=%u borrowed=%d left=%u ammo=%u/%u right=%u ammo=%u/%u ready=%u",
                   pilot->entity,borrowed!=NULL,arm_entities[0],hud.arms[0].ammo.current,
                   hud.arms[0].ammo.maximum,arm_entities[1],hud.arms[1].ammo.current,hud.arms[1].ammo.maximum,ready);
 }
 ml_combat_publish(&hud);
}
#endif

