#ifndef ML_ARSENAL_H
#define ML_ARSENAL_H
/* Mech Lab v0.7: ten uniquely-registered exosuit attachments, with private
   mutable component records. Never change the vanilla donor records.
   Projectile definitions / shared visual resources remain inherited. */
#include "ml_arsenal_api.h"
#define MLA_GATLING  UINT64_C(0x08F6089289C83D22)
#define MLA_ROCKET   UINT64_C(0x824B7E0C4C879EB5)
#define MLA_AC_L     UINT64_C(0xE5F64DCC3BFE9DD1)
#define MLA_AC_R     UINT64_C(0xFF9878576A4C543B)
#define MLA_LUMBERER_FLAMER_L UINT64_C(0x0736BEE2D6328726)
#define MLA_LUMBERER_CANNON_R UINT64_C(0x17C5D12D8D5DEE2C)
#define MLA_BREAKTHROUGH_SHIELD_L UINT64_C(0x65489809A8181B96)
#define MLA_BREAKTHROUGH_FLAK_R UINT64_C(0xDF51FE8D62F294BE)
#define MLA_LEFT_MIRROR_UNIT UINT64_C(0xFEA2FD51E5D3192F)

#define MLA_MAGAZINE 0
#define MLA_ROUNDS_FEED 1
#define MLA_DEFENSIVE 2
#define MLA_HEAT_FEED 3
#define MLA_PULSE_HEAT_FEED 4
#define MLA_TESLA_FEED 5
/* Keep saved equipment IDs and the experimental implementation available. */
#define ML_ENABLE_TESLA 0
#define MLA_CHEMICAL_FEED 6
#define MLA_RAIL_FEED 7
#define MLA_HOWITZER_FEED 8
#define MLA_MICRO_ROCKET_FEED 9
#define MLA_FLAMER_FUEL 10
#define MLA_PILEDRIVER_FEED 11
#define MLA_AMC_FEED 12
#define MLA_HSG_FEED 13
static int ml_single_round_reload(int feed){return feed==MLA_HOWITZER_FEED || feed==MLA_PILEDRIVER_FEED || feed==MLA_AMC_FEED || feed==MLA_HSG_FEED;}
static int ml_spray_uses_fuel(int feed){return feed==MLA_CHEMICAL_FEED || feed==MLA_FLAMER_FUEL;}
#define ML_REPEATER_LEFT (ML_NEW_ARM_ASSET "phased_repeater_left")
#define ML_REPEATER_RIGHT (ML_NEW_ARM_ASSET "phased_repeater_right")
#define ML_NEW_ARM_ASSET "somethinglurks/exolab/arms/"
#define ML_NEW_ARM(id,name,side,base,feed,position) \
 {"somethinglurks.weapon." id "-" side,ML_NEW_ARM_ASSET name "_" side "/entity", \
  base,0,0,0,0,0,feed,0,-1,position,ML_NEW_ARM_ASSET name "_" side}

typedef struct MlArsenalDef {
 const char *id, *resource_name;
 uint64_t base, entity;
 uint32_t ready, base_capacity;
 int mirror, compatriot;
 int ammo_type;
 uint64_t donor_chassis; /* optional: fail-closed mount identity verification */
 int donor_slot;
 uint32_t position;
 const char *model; /* private HD2SDK Unit, bones, and state machine */
} MlArsenalDef;
static MlArsenalDef ml_arsenal[] = {
 {ML_W_PATRIOT_ROCKET_L,     "somethinglurks/mechlab/arsenal/patriot_rocket_l",     MLA_ROCKET, 0,0,0,0,0,MLA_MAGAZINE,0,-1,ML_W_POSITION_LEFT,NULL},
 {ML_W_PATRIOT_GATLING_R,    "somethinglurks/mechlab/arsenal/patriot_gatling_r",    MLA_GATLING,0,0,0,0,0,MLA_MAGAZINE,0,-1,ML_W_POSITION_RIGHT,NULL},
 {ML_W_EMANCIPATOR_AC_L,    "somethinglurks/mechlab/arsenal/emancipator_ac_l",      MLA_AC_L,  0,0,0,0,0,MLA_MAGAZINE,0,-1,ML_W_POSITION_LEFT,NULL},
 {ML_W_EMANCIPATOR_AC_R,    "somethinglurks/mechlab/arsenal/emancipator_ac_r",      MLA_AC_R,  0,0,0,0,0,MLA_MAGAZINE,0,-1,ML_W_POSITION_RIGHT,NULL},
 {ML_W_COMPATRIOT_GAT_L,    "somethinglurks/mechlab/arsenal/compatriot_gatling_l",  MLA_GATLING,0,0,0,1,1,MLA_MAGAZINE,0,-1,ML_W_POSITION_LEFT,NULL},
 {ML_W_COMPATRIOT_GAT_R,    "somethinglurks/mechlab/arsenal/compatriot_gatling_r",  MLA_GATLING,0,0,0,0,1,MLA_MAGAZINE,0,-1,ML_W_POSITION_RIGHT,NULL},
 {ML_W_LUMBERER_FLAMER_L,   "somethinglurks/mechlab/arsenal/lumberer_flamer_l",     MLA_LUMBERER_FLAMER_L,0,0,0,0,0,MLA_MAGAZINE,HF_ENTITY_EXO51_LUMBERER_EXOSUIT,0,ML_W_POSITION_LEFT,NULL},
 {ML_W_LUMBERER_CANNON_R,   "somethinglurks/mechlab/arsenal/lumberer_cannon_r",     MLA_LUMBERER_CANNON_R,0,0,0,0,0,MLA_MAGAZINE,HF_ENTITY_EXO51_LUMBERER_EXOSUIT,1,ML_W_POSITION_RIGHT,NULL},
 {ML_W_BREAKTHROUGH_SHIELD_L,"somethinglurks/mechlab/arsenal/breakthrough_shield_l", MLA_BREAKTHROUGH_SHIELD_L,0,0,0,0,0,MLA_DEFENSIVE,HF_ENTITY_EXO55_BREAKTHROUGH_EXOSUIT,0,ML_W_POSITION_LEFT,NULL},
 {ML_W_BREAKTHROUGH_FLAK_R, "somethinglurks/mechlab/arsenal/breakthrough_flak_r",   MLA_BREAKTHROUGH_FLAK_R,0,0,0,0,0,MLA_ROUNDS_FEED,HF_ENTITY_EXO55_BREAKTHROUGH_EXOSUIT,1,ML_W_POSITION_RIGHT,NULL},
 {ML_W_PATRIOT_GATLING_L,    "somethinglurks/mechlab/arsenal/patriot_gatling_l",    MLA_GATLING,0,0,0,1,0,MLA_MAGAZINE,0,-1,ML_W_POSITION_LEFT,NULL},
 {ML_W_PATRIOT_ROCKET_R,     "somethinglurks/mechlab/arsenal/patriot_rocket_r",     MLA_ROCKET, 0,0,0,0,0,MLA_MAGAZINE,0,-1,ML_W_POSITION_RIGHT,"somethinglurks/exolab/mirrored/patriot_rocket_right"},
 {ML_W_LUMBERER_CANNON_L,   "somethinglurks/mechlab/arsenal/lumberer_cannon_l",     MLA_LUMBERER_CANNON_R,0,0,0,0,0,MLA_MAGAZINE,HF_ENTITY_EXO51_LUMBERER_EXOSUIT,1,ML_W_POSITION_LEFT,"somethinglurks/exolab/mirrored/lumberer_cannon_left"},
 {ML_W_LUMBERER_FLAMER_R,   "somethinglurks/mechlab/arsenal/lumberer_flamethrower_r",     MLA_LUMBERER_FLAMER_L,0,0,0,0,0,MLA_MAGAZINE,HF_ENTITY_EXO51_LUMBERER_EXOSUIT,0,ML_W_POSITION_RIGHT,"somethinglurks/exolab/mirrored/lumberer_flamethrower_right"},
 {ML_W_BREAKTHROUGH_FLAK_L, "somethinglurks/mechlab/arsenal/breakthrough_flak_l",   MLA_BREAKTHROUGH_FLAK_R,0,0,0,0,0,MLA_ROUNDS_FEED,HF_ENTITY_EXO55_BREAKTHROUGH_EXOSUIT,1,ML_W_POSITION_LEFT,"somethinglurks/exolab/mirrored/breakthrough_flak_left"},
 {ML_W_BREAKTHROUGH_SHIELD_R,"somethinglurks/mechlab/arsenal/breakthrough_shield_r", MLA_BREAKTHROUGH_SHIELD_L,0,0,0,0,0,MLA_DEFENSIVE,HF_ENTITY_EXO55_BREAKTHROUGH_EXOSUIT,0,ML_W_POSITION_RIGHT,"somethinglurks/exolab/mirrored/breakthrough_shield_right"},
 ML_NEW_ARM("suffrage","suffrage","left",MLA_LUMBERER_CANNON_R,MLA_MAGAZINE,ML_W_POSITION_LEFT),
 ML_NEW_ARM("suffrage","suffrage","right",MLA_LUMBERER_CANNON_R,MLA_MAGAZINE,ML_W_POSITION_RIGHT),
 ML_NEW_ARM("phased-plasma-repeater","phased_repeater","left",MLA_AC_L,MLA_MAGAZINE,ML_W_POSITION_LEFT),
 ML_NEW_ARM("phased-plasma-repeater","phased_repeater","right",MLA_AC_R,MLA_MAGAZINE,ML_W_POSITION_RIGHT),
 ML_NEW_ARM("guillotine","guillotine","left",HF_ENTITY_LAS98_LASER_CANNON,MLA_HEAT_FEED,ML_W_POSITION_LEFT),
 ML_NEW_ARM("guillotine","guillotine","right",HF_ENTITY_LAS98_LASER_CANNON,MLA_HEAT_FEED,ML_W_POSITION_RIGHT),
 ML_NEW_ARM("eagle-roar","eagle_roar","left",MLA_GATLING,MLA_MAGAZINE,ML_W_POSITION_LEFT),
 ML_NEW_ARM("eagle-roar","eagle_roar","right",MLA_GATLING,MLA_MAGAZINE,ML_W_POSITION_RIGHT),
 ML_NEW_ARM("gladius","gladius","left",HF_ENTITY_LAS16_SICKLE,MLA_PULSE_HEAT_FEED,ML_W_POSITION_LEFT),
 ML_NEW_ARM("gladius","gladius","right",HF_ENTITY_LAS16_SICKLE,MLA_PULSE_HEAT_FEED,ML_W_POSITION_RIGHT),
 {"somethinglurks.weapon.tesla-left",ML_NEW_ARM_ASSET "tesla_left/native_arc_trial",
  HF_ENTITY_ARC3_ARC_THROWER,0,0,0,0,0,MLA_TESLA_FEED,0,-1,ML_W_POSITION_LEFT,ML_NEW_ARM_ASSET "tesla_left"},
 {"somethinglurks.weapon.tesla-right",ML_NEW_ARM_ASSET "tesla_right/native_arc_trial",
  HF_ENTITY_ARC3_ARC_THROWER,0,0,0,0,0,MLA_TESLA_FEED,0,-1,ML_W_POSITION_RIGHT,ML_NEW_ARM_ASSET "tesla_right"},
 ML_NEW_ARM("chemical","chemical","left",MLA_LUMBERER_FLAMER_L,MLA_CHEMICAL_FEED,ML_W_POSITION_LEFT),
 ML_NEW_ARM("chemical","chemical","right",MLA_LUMBERER_FLAMER_L,MLA_CHEMICAL_FEED,ML_W_POSITION_RIGHT),
 ML_NEW_ARM("libertas","libertas","left",HF_ENTITY_RS422_RAILGUN,MLA_RAIL_FEED,ML_W_POSITION_LEFT),
 ML_NEW_ARM("libertas","libertas","right",HF_ENTITY_RS422_RAILGUN,MLA_RAIL_FEED,ML_W_POSITION_RIGHT),
 {"somethinglurks.weapon.howitzer-left",ML_NEW_ARM_ASSET "hehow120_left/entity",
  HF_ENTITY_GR8_RECOILLESS_RIFLE,0,0,0,0,0,MLA_HOWITZER_FEED,0,-1,ML_W_POSITION_LEFT,ML_NEW_ARM_ASSET "hehow120_right"},
 {"somethinglurks.weapon.howitzer-right",ML_NEW_ARM_ASSET "hehow120_right/entity",
  HF_ENTITY_GR8_RECOILLESS_RIFLE,0,0,0,0,0,MLA_HOWITZER_FEED,0,-1,ML_W_POSITION_RIGHT,ML_NEW_ARM_ASSET "hehow120_left"},
 {"somethinglurks.weapon.micro-rockets-left",ML_NEW_ARM_ASSET "micro_rockets_left/entity",
  MLA_ROCKET,0,0,0,0,0,MLA_MICRO_ROCKET_FEED,0,-1,ML_W_POSITION_LEFT,ML_NEW_ARM_ASSET "micro_rockets"},
 {"somethinglurks.weapon.micro-rockets-right",ML_NEW_ARM_ASSET "micro_rockets_right/entity",
  MLA_ROCKET,0,0,0,0,0,MLA_MICRO_ROCKET_FEED,0,-1,ML_W_POSITION_RIGHT,ML_NEW_ARM_ASSET "micro_rockets"},
 ML_NEW_ARM("piledriver","piledriver","left",HF_ENTITY_GR8_RECOILLESS_RIFLE,MLA_PILEDRIVER_FEED,ML_W_POSITION_LEFT),
 ML_NEW_ARM("piledriver","piledriver","right",HF_ENTITY_GR8_RECOILLESS_RIFLE,MLA_PILEDRIVER_FEED,ML_W_POSITION_RIGHT),
 ML_NEW_ARM("duam108","duam108","left",HF_ENTITY_GR8_RECOILLESS_RIFLE,MLA_AMC_FEED,ML_W_POSITION_LEFT),
 ML_NEW_ARM("duam108","duam108","right",HF_ENTITY_GR8_RECOILLESS_RIFLE,MLA_AMC_FEED,ML_W_POSITION_RIGHT),
 ML_NEW_ARM("mgl33","mgl3","left",MLA_LUMBERER_CANNON_R,MLA_MAGAZINE,ML_W_POSITION_LEFT),
 ML_NEW_ARM("mgl33","mgl3","right",MLA_LUMBERER_CANNON_R,MLA_MAGAZINE,ML_W_POSITION_RIGHT),
 ML_NEW_ARM("hsg121","hsg121","left",HF_ENTITY_GR8_RECOILLESS_RIFLE,MLA_HSG_FEED,ML_W_POSITION_LEFT),
 ML_NEW_ARM("hsg121","hsg121","right",HF_ENTITY_GR8_RECOILLESS_RIFLE,MLA_HSG_FEED,ML_W_POSITION_RIGHT),
};
#undef ML_NEW_ARM
#define MLA_COUNT ((int)(sizeof(ml_arsenal)/sizeof(ml_arsenal[0])))
enum { MLA_FIRST_NEW_ARM=MLA_COUNT-28 };
/* Only give each clone private records the donor is expected to possess.
   The shield has no ammo record, and the Breakthrough flak uses WeaponRounds
   rather than WeaponMagazine. A flamer's spray parameters are private too. */
static const char *const ml_private_mag[] = {
 "WeaponDataComponentData", "ProjectileWeaponComponentData", "WeaponMagazineComponentData",
 "WeaponWindUpComponentData", "HealthComponentData",NULL
};
static const char *const ml_private_flamer[] = {
 "WeaponDataComponentData", "SprayWeaponComponentData", "WeaponMagazineComponentData",
 "WeaponWindUpComponentData", "HealthComponentData",NULL
};
static const char *const ml_private_flak[] = {
 "WeaponDataComponentData", "ProjectileWeaponComponentData", "WeaponRoundsComponentData",
 "WeaponWindUpComponentData", "HealthComponentData",NULL
};
static const char *const ml_private_shield[] = {
 "HealthComponentData",NULL
};
static const char *const ml_private_beam[]={
 "WeaponDataComponentData","BeamWeaponComponentData","WeaponHeatComponentData",NULL
};
static const char *const ml_private_pulse_heat[]={
 "WeaponDataComponentData","ProjectileWeaponComponentData","WeaponHeatComponentData",NULL
};
static const char *const ml_private_beam_health[]={
 "WeaponDataComponentData","BeamWeaponComponentData","WeaponHeatComponentData","HealthComponentData",NULL
};
static const char *const ml_private_pulse_health_arm[]={
 "WeaponDataComponentData","ProjectileWeaponComponentData","WeaponHeatComponentData","HealthComponentData",NULL
};
static const char *ml_arsenal_issues[MLA_COUNT];
static int ml_arm_refuse(const MlArsenalDef *arm,const char *reason){
 for(int i=0;i<MLA_COUNT;i++)if(arm==&ml_arsenal[i]){
  __atomic_store_n(&ml_arsenal_issues[i],reason,__ATOMIC_RELEASE);break;
 }
 return 0;
}
#include "ml_new_arm_setup.h"
#include "ml_gladius_fx.h"
static uint64_t ml_private_mount(uint64_t base);
#include "ml_expansion_weapons.h"
static uint64_t ml_energy_legacy[MLA_COUNT],ml_energy_durable[MLA_COUNT];
static int ml_heat_feed(int feed){return feed==MLA_HEAT_FEED || feed==MLA_PULSE_HEAT_FEED;}
static int ml_plasma_resource(uint64_t resource){
 if(!resource)return 0;
 for(int i=MLA_FIRST_NEW_ARM;i<MLA_COUNT;i++)
  if(ml_arsenal[i].entity==resource && ml_is_plasma_repeater(&ml_arsenal[i]))return 1;
 return 0;
}
static int ml_energy_arm_type(uint64_t resource){
 if(resource)for(int i=0;i<MLA_COUNT;i++)
  if((ml_arsenal[i].entity==resource || ml_energy_legacy[i]==resource) && ml_heat_feed(ml_arsenal[i].ammo_type))
   return ml_arsenal[i].ammo_type;
 return 0;
}
static int ml_arm_runtime_feed(const MlArsenalDef *arm){
 if(arm->base==MLA_LUMBERER_FLAMER_L && arm->ammo_type==MLA_MAGAZINE)return MLA_FLAMER_FUEL;
 return arm->ammo_type;
}
static int ml_expansion_feed(uint64_t resource){
 if(resource)for(int i=0;i<MLA_COUNT;i++){
  const MlArsenalDef *arm=&ml_arsenal[i];
  if(arm->entity!=resource)continue;
  const int feed=ml_arm_runtime_feed(arm);
  return feed>=MLA_TESLA_FEED?feed:0;
 }
 return 0;
}
/* External registry is deliberately distinct from Mech Lab-owned clones.
 * Only verified private component records and manifest-listed IDs are accepted.
 * All access is on the HellForge game thread. No dynamically-owned strings. */
#define MLA_EXTERNAL_MAX 32
#define MLA_EXTERNAL_ID 96
static struct MlExternalWeapon {
 char id[MLA_EXTERNAL_ID];
 uint64_t entity, donor;
 HfMod *owner; /* owning provider; all record reads game-thread only */
 uint32_t mask, capacity, kind;
 int ready;
} ml_external[MLA_EXTERNAL_MAX];
static int ml_external_count;
static uint32_t ml_external_generation; /* changes only on record activation/change */
static int ml_external_catalog_ready;
static void ml_external_copy(char*out,const char*src){
 int i=0;while(i<MLA_EXTERNAL_ID-1&&src[i]){out[i]=src[i];i++;}out[i]=0;
}
static const MlEquipment*ml_external_manifest(const char*id){
 if(!ml_external_catalog_ready)return NULL;
 for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,id)&&ml_equal(g_equip[i].kind,"weapon"))return &g_equip[i];
 return NULL;
}
static int ml_external_verify(HfMod*owner,uint64_t entity,uint64_t donor,uint32_t kind,uint32_t*capacity){
 if(!owner||!g_mod||!entity||!donor||entity==donor||!capacity)return 0;
 if(kind==ML_W_FEED_MAGAZINE){
  const HfWeaponMagazine*m=hf_record(owner,entity,HfWeaponMagazine);
  const HfWeaponMagazine*d=hf_record(owner,donor,HfWeaponMagazine);
  if(!m||!d||m==d)return 0;
  *capacity=m->capacity;return 1;
 }
 if(kind==ML_W_FEED_ROUNDS){
  const HfWeaponRounds*m=hf_record(owner,entity,HfWeaponRounds);
  const HfWeaponRounds*d=hf_record(owner,donor,HfWeaponRounds);
  if(!m||!d||m==d)return 0;
  *capacity=m->starting_rounds;return 1;
 }
 if(kind==ML_W_FEED_DEFENSIVE){
  const HfHealth*m=hf_record(owner,entity,HfHealth);
  const HfHealth*d=hf_record(owner,donor,HfHealth);
  if(!m||!d||m==d)return 0;
  *capacity=0;return 1;
 }
 return 0;
}
/* Shared provider record-access proof for passives and read-only previews.
 * A manifest entry alone never proves a writable independent component. */
static int ml_external_private_component(const struct MlExternalWeapon*e,const char*component){
 if(!e||!component)return 0;
 if(ml_equal(component,"HealthComponentData")){
  const HfHealth *own=hf_record(e->owner,e->entity,HfHealth);
  const HfHealth *donor=hf_record(e->owner,e->donor,HfHealth);
  return own && donor && own!=donor;
 }
 if(ml_equal(component,"WeaponMagazineComponentData")){
  const HfWeaponMagazine*own=hf_record(e->owner,e->entity,HfWeaponMagazine);
  const HfWeaponMagazine*donor=hf_record(e->owner,e->donor,HfWeaponMagazine);
  return own&&donor&&own!=donor&&e->kind==ML_W_FEED_MAGAZINE;
 }
 if(ml_equal(component,"WeaponRoundsComponentData")){
  const HfWeaponRounds*own=hf_record(e->owner,e->entity,HfWeaponRounds);
  const HfWeaponRounds*donor=hf_record(e->owner,e->donor,HfWeaponRounds);
  return own&&donor&&own!=donor&&e->kind==ML_W_FEED_ROUNDS;
 }
 if(ml_equal(component,"ProjectileWeaponComponentData")){
  const HfProjectileWeapon*own=hf_record(e->owner,e->entity,HfProjectileWeapon);
  const HfProjectileWeapon*donor=hf_record(e->owner,e->donor,HfProjectileWeapon);
  return own&&donor&&own!=donor;
 }
 if(ml_equal(component,"WeaponDataComponentData")){
  const HfWeaponData*own=hf_record(e->owner,e->entity,HfWeaponData);
  const HfWeaponData*donor=hf_record(e->owner,e->donor,HfWeaponData);
  return own&&donor&&own!=donor;
 }
 return 0;
}
static int ml_external_ballistic(const struct MlExternalWeapon*e){
 /* No automatic fire-rate boost on defensive, rocket, or spray weapons.
  * Clones with a genuinely private ProjectileWeapon record are eligible. */
 return e && e->kind!=ML_W_FEED_DEFENSIVE && e->donor!=MLA_ROCKET &&
   e->donor!=MLA_LUMBERER_FLAMER_L &&
   ml_external_private_component(e,"ProjectileWeaponComponentData");
}

static const MlArsenalDef* ml_arsenal_find(const char *id){
 if(!id)return NULL;
 for(int i=0;i<MLA_COUNT;i++)if(ml_equal(id,ml_arsenal[i].id))return &ml_arsenal[i];
 return NULL;
}
static unsigned ml_external_masks[ML_EQUIPMENT];
static void ml_publish_external(const char *id,unsigned mask){
 for(int i=0;i<g_equip_count;i++)if(ml_equal(id,g_equip[i].id)){
  __atomic_store_n(&ml_external_masks[i],mask,__ATOMIC_RELEASE);break;
 }
}
static void ml_unpublish_external(const char *id){
 for(int i=0;i<ml_external_count;i++)if(ml_external[i].ready && ml_equal(id,ml_external[i].id)){
  ml_external[i].ready=0;ml_external_generation++;
  ml_publish_external(id,0);ml_external_stats_dirty();break;
 }
}
static int ml_arsenal_external_register(HfMod*owner,const MlExternalWeaponRegistration*r){
 if(!owner||!r||r->size<sizeof(MlExternalWeaponRegistration)||!r->equipment_id||
    !ml_safe_id(r->equipment_id)||!r->position_mask||
    (r->position_mask&~(ML_W_POSITION_LEFT|ML_W_POSITION_RIGHT)))return 0;
 if(ml_arsenal_find(r->equipment_id))return 0; /* built-in ID reserved */
 const MlEquipment*item=ml_external_manifest(r->equipment_id);
 if(!item||!item->mount_mask||(r->position_mask&~item->mount_mask))return 0;
 int found=-1;
 for(int i=0;i<ml_external_count;i++)if(ml_equal(ml_external[i].id,r->equipment_id)){found=i;break;}
 if(found>=0 && (ml_external[found].entity!=r->entity ||
                  ml_external[found].donor!=r->donor_entity ||
                  (ml_external[found].owner && ml_external[found].owner!=owner)))return 0;
 if(found<0&&ml_external_count>=MLA_EXTERNAL_MAX)return 0;
 uint32_t capacity=0;
 if(!ml_external_verify(owner,r->entity,r->donor_entity,r->feed_kind,&capacity)){
  if(found>=0)ml_unpublish_external(r->equipment_id);
  return 0;
 }
 int changed=found<0;
 if(found>=0 && (!ml_external[found].ready || ml_external[found].capacity!=capacity))changed=1;
 if(found<0){found=ml_external_count++;ml_external_copy(ml_external[found].id,r->equipment_id);}
 ml_external[found].entity=r->entity;
 ml_external[found].donor=r->donor_entity;
 ml_external[found].owner=owner;
 ml_external[found].mask=r->position_mask;
 ml_external[found].kind=r->feed_kind;
 ml_external[found].capacity=capacity;
 ml_external[found].ready=1;
 ml_publish_external(r->equipment_id,r->position_mask);
 if(changed){
  ml_external_generation++; /* active profile passives will reapply on next ship tick */
  ml_external_stats_dirty();
 }
 return 1;
}
static int ml_arsenal_supports(const char *id,uint32_t mask){
 if(!id||!mask||(mask&~(ML_W_POSITION_LEFT|ML_W_POSITION_RIGHT)))return 0;
 for(int i=0;i<MLA_COUNT;i++)if(ml_equal(ml_arsenal[i].id,id))
  return (ML_ENABLE_TESLA || ml_arsenal[i].ammo_type!=MLA_TESLA_FEED) && !(mask&~ml_arsenal[i].position);
 for(int i=0;i<ml_external_count;i++)if(ml_external[i].ready&&ml_equal(ml_external[i].id,id))
  return !(mask&~ml_external[i].mask);
 return 0;
}
static uint64_t ml_arsenal_resolve(const char *id){
 const MlArsenalDef *d=ml_arsenal_find(id);
 if(d)return d->ready?d->entity:0;
 for(int i=0;i<ml_external_count;i++)if(ml_external[i].ready&&ml_equal(ml_external[i].id,id))return ml_external[i].entity;
 return 0;
}
static uint32_t ml_arsenal_capacity(const char *id){
 const MlArsenalDef*d=ml_arsenal_find(id);
 if(d)return d->ready?d->base_capacity:0;
 for(int i=0;i<ml_external_count;i++)if(ml_external[i].ready&&ml_equal(ml_external[i].id,id))return ml_external[i].capacity;
 return 0;
}
static const MlArsenalApi g_arsenal_api = {
 sizeof(MlArsenalApi),ML_ARSENAL_ABI,ml_arsenal_resolve,ml_arsenal_capacity,
 ml_arsenal_external_register,ml_arsenal_supports
};
ML_EXPORT const MlArsenalApi*mechlab_get_arsenal_api(uint32_t abi){return abi==ML_ARSENAL_ABI?&g_arsenal_api:NULL;}
static const HfEntityPart ml_energy_arm_parts[]={
 {"HealthComponentData",MLA_GATLING},{0}
};
static const char *const ml_energy_durable_names[]={
 ML_NEW_ARM_ASSET "guillotine_left/durable",
 ML_NEW_ARM_ASSET "guillotine_right/durable",
 ML_NEW_ARM_ASSET "gladius_left/durable",
 ML_NEW_ARM_ASSET "gladius_right/durable"
};
/* Declare the shield HP as an EXOLab field from registration, before editor overrides.
   A subsequent edit on the EXOLab page remains authoritative. */
static const HfSet ml_shield_values[]={{HF_FIELD(Health,health),HF_I32(800)},{0}};
static HfEntityDef ml_shield_defs[2];
static uint64_t ml_register_shield(HfMod *mod,const HfApi *api,const HfEntity *e,int right){
 if(!api->register_entity)return api->add_entity(mod,e);
 HfEntityDef *d=&ml_shield_defs[right!=0];
 *d=(HfEntityDef){.size=sizeof *d,.name=e->name,.unit=e->unit,.base=e->base,.own_all=1,.set=ml_shield_values};
 return api->register_entity(mod,d);
}
static int ml_shield_valid(const HfHealth *health,const HfHealth *base){
 return health && health!=base && health->health>0 && health->health<=1000000;
}
static uint64_t ml_private_mount(uint64_t base){
 for(int i=0;i<MLA_FIRST_NEW_ARM;i++)if(ml_arsenal[i].base==base && ml_arsenal[i].position==ML_W_POSITION_RIGHT &&
    ml_arsenal[i].ready && ml_arsenal[i].entity && ml_arsenal[i].entity!=base)return ml_arsenal[i].entity;
 return 0;
}
static void ml_arsenal_register(HfMod*mod){
 const HfApi *a=HF_API(mod);
 ml_new_arm_types(mod);
 ml_expansion_types(mod);
 for(int i=0;i<MLA_COUNT;i++){
  MlArsenalDef*d=&ml_arsenal[i];
  if(!ML_ENABLE_TESLA && d->ammo_type==MLA_TESLA_FEED)continue;
  HfEntity e={0};e.size=sizeof e;e.base=d->base;e.name=d->resource_name;
  if(d->ammo_type==MLA_HEAT_FEED)e.own_components=ml_private_beam;
  else if(d->ammo_type==MLA_PULSE_HEAT_FEED)e.own_components=ml_private_pulse_heat;
  else if(d->ammo_type==MLA_DEFENSIVE)e.own_components=ml_private_shield;
  else if(d->ammo_type==MLA_ROUNDS_FEED)e.own_components=ml_private_flak;
  else if(d->base==MLA_LUMBERER_FLAMER_L)e.own_components=ml_private_flamer;
  else e.own_components=ml_private_mag;
  /* Ask SDK 20 to privatize every known component in addition to the required fields. */
  e.own_all=1;
  if(d->ammo_type>=MLA_TESLA_FEED)ml_expansion_entity(&e,d->ammo_type);
  /* Proven Compatriot left mirror gets its own Unit record. */
  if(d->model)e.unit=d->model;
  else if(d->mirror)e.unit="somethinglurks/mechlab/arsenal/compatriot_left_unit_staging";
  d->entity=d->ammo_type==MLA_DEFENSIVE?ml_register_shield(mod,a,&e,d->position==ML_W_POSITION_RIGHT):a->add_entity(mod,&e);
  if(d->entity && (d->ammo_type==MLA_RAIL_FEED || ml_single_round_reload(d->ammo_type))){
   const int magazine=ml_single_round_reload(d->ammo_type);
   const int variant=d->ammo_type==MLA_HSG_FEED?4:d->ammo_type==MLA_AMC_FEED?3:d->ammo_type==MLA_PILEDRIVER_FEED?2:magazine;
   e.name=ml_at_durable_names[variant][d->position==ML_W_POSITION_RIGHT];
   e.parts=ml_at_mount_health;
   e.own_components=magazine?ml_howitzer_durable_components:ml_rail_durable_components;
   ml_at_durable[i]=a->add_entity(mod,&e);
  }
  if(ml_heat_feed(d->ammo_type) && d->entity){
   ml_energy_legacy[i]=d->entity;
   const unsigned side=d->position==ML_W_POSITION_RIGHT;
   e.name=ml_energy_durable_names[(d->ammo_type==MLA_PULSE_HEAT_FEED?2:0)+side];
   e.parts=ml_energy_arm_parts;
   e.own_components=d->ammo_type==MLA_HEAT_FEED?ml_private_beam_health:ml_private_pulse_health_arm;
   ml_energy_durable[i]=a->add_entity(mod,&e);
  }
  a->log(mod,"EXOLAB ARSENAL REGISTER: %s clone=%016llx base=%016llx type=%d %s",
   d->id,(unsigned long long)d->entity,(unsigned long long)d->base,d->ammo_type,
   d->entity?"OK":"FAILED - option will not deploy");
 }
}
static void ml_arsenal_retain(HfMod*mod,const char*label,uint64_t entity){
 const HfApi*a=HF_API(mod);
 const HfLoadoutPackage *p=hf_record(mod,entity,HfLoadoutPackage);
 if(p && p->package && !a->load_package(mod,p->package))
  a->log(mod,"EXOLAB ARSENAL PACKAGE: %s package=%016llx load request failed",label,(unsigned long long)p->package);
}
static uint64_t ml_arsenal_unavailable;
static void ml_arsenal_issue(unsigned index,const char *reason){
 __atomic_store_n(&ml_arsenal_issues[index],reason,__ATOMIC_RELEASE);
}
static unsigned ml_addon_arms_unavailable;
static const char *const ml_bundled_arm_ids[]={
 "somethinglurks.weapon.spearhead-loft-left","somethinglurks.weapon.ballista-right",
 "somethinglurks.weapon.heavy-machine-gun-left","somethinglurks.weapon.heavy-machine-gun-right",
 "somethinglurks.weapon.swarm57-left","somethinglurks.weapon.swarm57-right"
};
#include "ml_arm_status.h"
static float ml_addon_registration_delay;

static void ml_bundled_registration_tick(HfMod *mod,uint32_t state,float dt){
 if((state!=HF_STATE_SHIP && state!=HF_STATE_PREPARE_MISSION && state!=HF_STATE_MISSION) || !ml_arsenal_unavailable || !(dt>0.f && dt<=1.f))return;
 ml_addon_registration_delay-=dt;
 if(ml_addon_registration_delay>0.f)return;
 ml_addon_registration_delay=1.f;
 unsigned unavailable=0;
 for(unsigned i=0;i<sizeof ml_bundled_arm_ids/sizeof ml_bundled_arm_ids[0];i++)
  if(!ml_arsenal_resolve(ml_bundled_arm_ids[i]))unavailable|=1u<<i;
 if(unavailable!=__atomic_exchange_n(&ml_addon_arms_unavailable,unavailable,__ATOMIC_ACQ_REL))
  for(unsigned i=0;i<sizeof ml_bundled_arm_ids/sizeof ml_bundled_arm_ids[0];i++)
   if(unavailable&(1u<<i))HF_API(mod)->log(mod,"EXOLAB REGISTRATION: unavailable arm %s | %s",ml_bundled_arm_ids[i],ml_provider_reason(i));
}
static int ml_new_arm_entities_available,ml_new_arm_projectiles_available;
static void ml_arsenal_publish_registration(HfMod *mod){
 uint64_t status=UINT64_C(1)<<63;
 for(unsigned i=0;i<MLA_COUNT;i++){
  const MlArsenalDef *arm=&ml_arsenal[i];
  if(!arm->ready && (ML_ENABLE_TESLA || arm->ammo_type!=MLA_TESLA_FEED))
   status|=UINT64_C(1)<<i;
 }
 if(status!=__atomic_exchange_n(&ml_arsenal_unavailable,status,__ATOMIC_ACQ_REL))
  for(unsigned i=0;i<MLA_COUNT;i++)
   if(status&(UINT64_C(1)<<i))HF_API(mod)->log(mod,"EXOLAB REGISTRATION: unavailable arm %s | %s",ml_arsenal[i].id,ml_arsenal_issues[i]?ml_arsenal_issues[i]:"Registration incomplete");
}
_Static_assert(MLA_COUNT<63,"registration status must fit in the published mask");

static void ml_new_arm_finalize(HfMod *mod){
 if(!ml_new_arm_entities_available || !ml_new_arm_projectiles_available)return;
 const HfApi *api=HF_API(mod);
 for(int i=MLA_FIRST_NEW_ARM;i<MLA_COUNT;i++){
  MlArsenalDef *arm=&ml_arsenal[i];
  if(arm->ready || !arm->entity)continue;
  const uint64_t durable=ml_energy_durable[i];
  if(durable){
   const HfHealth *health=hf_record(mod,durable,HfHealth);
   const HfHealth *donor=hf_record(mod,MLA_GATLING,HfHealth);
   const HfUnit *unit=hf_record(mod,durable,HfUnit);
   if(health && health!=donor && health->health>0 &&
      unit && unit->unit==api->resource_hash(arm->model))arm->entity=durable;
   api->log(mod,"EXOLAB ENERGY ARM: %s private mount health=%s",arm->id,
            arm->entity==durable?"ready":"unavailable");
  }
  const HfUnit *model=hf_record(mod,arm->entity,HfUnit);
  const HfUnit *stock=hf_record(mod,arm->base,HfUnit);
  if(!model || model==stock || model->unit!=api->resource_hash(arm->model)){
   ml_arsenal_issue(i,!model?"Weapon model record missing. Verify EXOLab installation.":model==stock?"Weapon model still shared with its donor.":"Model ID mismatch. Check for mixed EXOLab versions.");
   continue;
  }
  if(arm->ammo_type>=MLA_TESLA_FEED){
   const HfRef legacy=arm->entity,at_durable=ml_at_durable[i];
   if(at_durable){
    const HfHealth *health=hf_record(mod,at_durable,HfHealth);
    const HfHealth *donor=hf_record(mod,MLA_LUMBERER_CANNON_R,HfHealth);
    const HfUnit *unit=hf_record(mod,at_durable,HfUnit);
    if(health && health!=donor && health->health>0 && unit && unit->unit==api->resource_hash(arm->model)){
     arm->entity=at_durable;
     arm->ready=ml_expansion_configure(mod,arm);
     if(!arm->ready)arm->entity=legacy;
    }
   }
   if(!arm->ready)arm->ready=ml_expansion_configure(mod,arm);
  }else if(arm->ammo_type==MLA_HEAT_FEED){
   arm->ready=ml_guillotine_configure(mod,arm);
  }else if(arm->ammo_type==MLA_PULSE_HEAT_FEED){
   arm->ready=ml_gladius_configure(mod,arm);
  }else{
   HfWeaponMagazine *mag=hf_record(mod,arm->entity,HfWeaponMagazine);
   const HfWeaponMagazine *donor=hf_record(mod,arm->base,HfWeaponMagazine);
   if(!mag || mag==donor)
    ml_arsenal_issue(i,!mag?"Weapon magazine missing. Check weapon registrations.":"Magazine shares the original record. Private copy required.");
   else arm->ready=ml_new_ballistic_configure(mod,arm,mag);
  }
  if(!arm->ready && durable && arm->entity==durable){
   arm->entity=ml_energy_legacy[i];
   arm->ready=arm->ammo_type==MLA_HEAT_FEED?
    ml_guillotine_configure(mod,arm):ml_gladius_configure(mod,arm);
  }
  if(arm->ready)ml_arsenal_issue(i,NULL);
  else if(!__atomic_load_n(&ml_arsenal_issues[i],__ATOMIC_ACQUIRE))
   ml_arsenal_issue(i,"The weapon configuration failed. Check the EXOLab log for this arm.");
  if(arm->ready)ml_arsenal_retain(mod,arm->id,arm->entity);
  api->log(mod,"EXOLAB NEW ARM: %s ready=%d capacity=%u",arm->id,arm->ready,arm->base_capacity);
 }
 ml_arsenal_publish_registration(mod);
}
static void ml_new_arm_rows_ready(HfMod *mod,HfEvent event,void *user){
 if(ml_new_arm_projectiles_available){
  __atomic_store_n(&ml_arsenal_unavailable,0,__ATOMIC_RELEASE);
  for(int i=MLA_FIRST_NEW_ARM;i<MLA_COUNT;i++)ml_arsenal[i].ready=0;
  ml_guillotine_beam_ready=0;
 }
 ml_bolt_watch=(struct MlBoltWatch){0};
 __atomic_store_n(&ml_bolt_warning,0,__ATOMIC_RELEASE);
 ml_new_arm_projectiles_ready(mod,event,user);
 ml_expansion_rows(mod);
 ml_new_arm_projectiles_available=1;
 ml_new_arm_finalize(mod);
}
/* Optional effects are retained for the entire process once requested. Wait
 * for mission prep or the first real hull in the ship's test yard. */
static int ml_effect_donors_pending;
static uint32_t ml_effect_yard_spawn;
static void ml_effect_donors_tick(HfMod *mod,uint32_t state){
 if(!ml_effect_donors_pending)return;
 if(state!=HF_STATE_PREPARE_MISSION && state!=HF_STATE_MISSION &&
    !(state==HF_STATE_SHIP && __atomic_load_n(&ml_effect_yard_spawn,__ATOMIC_ACQUIRE)))return;
 ml_effect_donors_pending=0;
 HF_API(mod)->log(mod,"EXOLAB effects package warmup state=%u",state);
 ml_arsenal_retain(mod,"Patriot",HF_ENTITY_EXO45_PATRIOT_EXOSUIT);
 ml_arsenal_retain(mod,"Patriot rocket",MLA_ROCKET);
 ml_arsenal_retain(mod,"Patriot Gatling",MLA_GATLING);
 ml_arsenal_retain(mod,"Emancipator",HF_ENTITY_EXO49_EMANCIPATOR_EXOSUIT);
 ml_arsenal_retain(mod,"Emancipator left autocannon",MLA_AC_L);
 ml_arsenal_retain(mod,"Emancipator right autocannon",MLA_AC_R);
 ml_arsenal_retain(mod,"PLAS-1 Scorcher projectile effects",HF_ENTITY_PLAS1_SCORCHER);
 ml_arsenal_retain(mod,"Lumberer",HF_ENTITY_EXO51_LUMBERER_EXOSUIT);
 ml_arsenal_retain(mod,"Lumberer left flamethrower",MLA_LUMBERER_FLAMER_L);
 ml_arsenal_retain(mod,"Lumberer right AT cannon",MLA_LUMBERER_CANNON_R);
 ml_arsenal_retain(mod,"Breakthrough",HF_ENTITY_EXO55_BREAKTHROUGH_EXOSUIT);
 ml_arsenal_retain(mod,"Breakthrough left shield",MLA_BREAKTHROUGH_SHIELD_L);
 ml_arsenal_retain(mod,"Breakthrough right flak",MLA_BREAKTHROUGH_FLAK_R);
 ml_arsenal_retain(mod,"LAS-98 beam effects",HF_ENTITY_LAS98_LASER_CANNON);
 /* LAS-16 bolts use the verified package directly in ml_bolt_tick. */
 ml_arsenal_retain(mod,"TD-110 Maelstrom projectile effects",HF_ENTITY_TD110_MAELSTROM);
 ml_arsenal_retain(mod,"TX-41 Sterilizer effects",HF_ENTITY_TX41_STERILIZER);
 if(ML_ENABLE_TESLA)ml_arsenal_retain(mod,"ARC-3 Arc Thrower effects",HF_ENTITY_ARC3_ARC_THROWER);
 ml_arsenal_retain(mod,"RS-422 Railgun effects",HF_ENTITY_RS422_RAILGUN);
 ml_arsenal_retain(mod,"Piledriver grenade contact effects",HF_ENTITY_G12_HIGH_EXPLOSIVE);
 ml_arsenal_retain(mod,"MGL-33 grenade effects",HF_ENTITY_GL28_BELTFED_GRENADE_LAUNCHER);
 ml_arsenal_retain(mod,"MGL-33 Pineapple clusters",HF_ENTITY_G7_PINEAPPLE);
 ml_arsenal_retain(mod,"AMC projectile effects",HF_ENTITY_APW1_ANTIMATERIEL_RIFLE);
 ml_arsenal_retain(mod,"GR-8 Howitzer reload effects",HF_ENTITY_GR8_RECOILLESS_RIFLE);
 ml_arsenal_retain(mod,"Pacifier observer shell effects",HF_ENTITY_AM23_EMS_MORTAR_SENTRY);
 ml_arsenal_retain(mod,"Chin gun observer round effects",HF_ENTITY_MG206_HEAVY_MACHINE_GUN);
 ml_arsenal_retain(mod,"Bastion Howitzer shell effects",HF_ENTITY_TD220_BASTION_MK_XVI);
}
static void ml_arsenal_entities_ready(HfMod*mod,HfEvent event,void*unused){
 (void)event;(void)unused;
 /* Entities-ready can fire again if the game's entity catalog reloads.
  * Force external providers to revalidate their private records. */
 for(int x=0;x<ml_external_count;x++)ml_external[x].ready=0;
 for(int x=0;x<ML_EQUIPMENT;x++)__atomic_store_n(&ml_external_masks[x],0u,__ATOMIC_RELEASE);
 __atomic_store_n(&ml_arsenal_unavailable,0,__ATOMIC_RELEASE);
 ml_external_generation++; /* re-registration must never inherit stale passives */
 const HfApi*a=HF_API(mod);
 /* Donor package residency, as already proven for Patriot and Compatriot. */
 ml_effect_donors_pending=1;
 int ok_count=0;
 for(int i=0;i<MLA_COUNT;i++){
  MlArsenalDef*d=&ml_arsenal[i];
  d->ready=0;
  ml_arsenal_issue(i,d->entity?NULL:"HellForge rejected the weapon registration");
  if(ml_energy_legacy[i])d->entity=ml_energy_legacy[i];
  if(i>=MLA_FIRST_NEW_ARM)continue;
  if(!d->entity)continue;
  if(d->model){
   const HfUnit *visual=hf_record(mod,d->entity,HfUnit);
   if(!visual || visual==hf_record(mod,d->base,HfUnit) || visual->unit!=a->resource_hash(d->model)){
    ml_arsenal_issue(i,"Private mirrored model record missing or invalid");
    a->log(mod,"EXOLAB ARSENAL: private mirrored Unit missing for %s",d->id);
    continue;
   }
  }
  if(d->ammo_type==MLA_DEFENSIVE){
   HfHealth*health=hf_record(mod,d->entity,HfHealth);
   const HfHealth*base=hf_record(mod,d->base,HfHealth);
   if(!ml_shield_valid(health,base)){
    ml_arsenal_issue(i,"EXOLab shield needs an independent, positive Health record. See the EXOLab log.");
    a->log(mod,"EXOLAB ARSENAL REFUSED: %s shield private Health failed clone=%d base=%d shared=%d private_hp=%d donor_hp=%d",
     d->id,health!=NULL,base!=NULL,health&&base&&health==base,health?health->health:-1,base?base->health:-1);continue;
   }
   d->base_capacity=0;
   d->ready=1;ok_count++;
   a->log(mod,"EXOLAB ARSENAL READY: %s clone=%016llx base=%016llx DEFENSIVE shield private health=%d (not a gun)",
    d->id,(unsigned long long)d->entity,(unsigned long long)d->base,health->health);
  }else if(d->ammo_type==MLA_ROUNDS_FEED){
   HfWeaponRounds*rounds=hf_record(mod,d->entity,HfWeaponRounds);
   const HfWeaponRounds*base=hf_record(mod,d->base,HfWeaponRounds);
   if(!rounds||rounds==base||!rounds->starting_rounds){
    ml_arsenal_issue(i,"Private ammunition feed record missing or shared");
    a->log(mod,"EXOLAB ARSENAL REFUSED: %s flak WeaponRounds clone failed clone=%d base=%d shared=%d",
     d->id,rounds!=NULL,base!=NULL,rounds&&base&&rounds==base);continue;
   }
   d->base_capacity=rounds->starting_rounds;
   d->ready=1;ok_count++;
   a->log(mod,"EXOLAB ARSENAL READY: %s clone=%016llx base=%016llx ROUNDS feed=%u private=1",
    d->id,(unsigned long long)d->entity,(unsigned long long)d->base,(unsigned)rounds->starting_rounds);
  }else{
   HfWeaponMagazine*mag=hf_record(mod,d->entity,HfWeaponMagazine);
   const HfWeaponMagazine*base=hf_record(mod,d->base,HfWeaponMagazine);
   if(!mag||mag==base||!mag->capacity){
    ml_arsenal_issue(i,"Private magazine record missing or shared");
    a->log(mod,"EXOLAB ARSENAL REFUSED: %s magazine clone failed clone=%d base=%d shared=%d",
     d->id,mag!=NULL,base!=NULL,mag&&base&&mag==base);continue;
   }
   if(d->mirror){
    HfUnit *visual=hf_record(mod,d->entity,HfUnit);
    const HfUnit *old=hf_record(mod,d->base,HfUnit);
    if(!visual||visual==old){
    ml_arsenal_issue(i,"Private mirrored model record missing or shared");
     a->log(mod,"EXOLAB ARSENAL REFUSED: mirror Unit was not private for %s",d->id);continue;
    }
    uint64_t before=visual->unit;
    visual->unit=MLA_LEFT_MIRROR_UNIT;
    a->log(mod,"EXOLAB ARSENAL MIRROR: %s unit %016llx -> %016llx",
     d->id,(unsigned long long)before,(unsigned long long)MLA_LEFT_MIRROR_UNIT);
   }
   if(d->compatriot)mag->capacity=2000;
   d->base_capacity=mag->capacity;
   d->ready=1;ok_count++;
   a->log(mod,"EXOLAB ARSENAL READY: %s clone=%016llx base=%016llx magazine=%u private=1",
    d->id,(unsigned long long)d->entity,(unsigned long long)d->base,(unsigned)mag->capacity);
  }
  ml_arsenal_retain(mod,"registered independent arm",d->entity);
 }
 ml_addon_registration_delay=5.f;
 __atomic_store_n(&ml_addon_arms_unavailable,0u,__ATOMIC_RELEASE);
 ml_new_arm_entities_available=1;
 ml_new_arm_finalize(mod);
 for(int i=MLA_FIRST_NEW_ARM;i<MLA_COUNT;i++)ok_count+=ml_arsenal[i].ready;
 a->log(mod,"EXOLAB ARSENAL SUMMARY: %d/%d independent arm attachments ready; vanilla data not written",ok_count,MLA_COUNT-(ML_ENABLE_TESLA?0:2));
}
#endif

