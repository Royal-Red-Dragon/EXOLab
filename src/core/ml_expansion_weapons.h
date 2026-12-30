#ifndef EXOLAB_EXPANSION_WEAPONS_H
#define EXOLAB_EXPANSION_WEAPONS_H

enum {
 ML_STERILIZER_DAMAGE=28u, /* build 25480438 DamageInfo catalog */
 ML_SPRAY_RECORD_BYTES=224u,
 ML_SPRAY_DAMAGE_OFFSET=0xc8u,
 ML_ACID_STORM_STATUS=55u,
 ML_HOWITZER_RESERVE=18u,
 ML_RAIL_CAPACITY=24u,
 ML_RAIL_NATIVE_ROUND=186u,
 ML_HOWITZER_BASTION_ROUND=13u
};
#define ML_RAIL_BASE_DAMAGE_SCALE 4.f
#define ML_RAIL_HIGH_CHARGE_DAMAGE 10.f
#define ML_RAIL_HIGH_CHARGE_PENETRATION 2.f
#define ML_HOWITZER_RELOAD_SECONDS 6.f
#define ML_AMC_RELOAD_SECONDS 5.f
static uint32_t ml_amc_damage,ml_amc_projectile;
static int ml_amc_ready;
#define ML_PILEDRIVER_RELOAD_SECONDS 7.f
#define ML_PILEDRIVER_FIRE_SECONDS (1.f/12.f)
#define ML_PILEDRIVER_RESERVE 18u
static uint32_t ml_piledriver_inert,ml_piledriver_damage,ml_piledriver_round,ml_piledriver_impact;
static int ml_piledriver_ready;
#define ML_RAIL_HEAT_PER_SECOND 16.f
#define ML_TESLA_CHARGE_HEAT_PER_SECOND 18.f
#define ML_TESLA_HELD_HEAT_PER_SECOND 5.f
#define ML_TESLA_FIRING_HEAT_PURGE 10.f
#define ML_CHEMICAL_FUEL_PER_SECOND 14.f
#define ML_EXPANSION_PATH ML_NEW_ARM_ASSET

static uint32_t ml_chemical_damage,ml_rail_damage,ml_rail_round;
static uint32_t ml_howitzer_hit,ml_howitzer_splash;
static int ml_rail_adjusted;
static uint32_t ml_shepherd_round;
static uint32_t ml_micro_hit,ml_micro_splash,ml_micro_blast,ml_micro_round,ml_howitzer_round,ml_howitzer_blast;
static int ml_micro_ready,ml_howitzer_ready,ml_shepherd_ready;
static void ml_chemical_acid(HfMod *mod){
 const HfApi *api=HF_API(mod);
 HfDamageInfo damage;
 uintptr_t row=ml_chemical_damage?api->damage_row(ml_chemical_damage):0;
 if(!row || api->read(row,&damage,sizeof damage) || damage.id!=ml_chemical_damage)return;
 /* Preserve the Sterilizer's existing gas buildup and append the weather
    debuff to the first available slot. */
#define ML_ADD_ACID(slot) \
 if(damage.status_##slot##_type==ML_ACID_STORM_STATUS)return; \
 if(!damage.status_##slot##_type){ \
  damage.status_##slot##_type=ML_ACID_STORM_STATUS; \
  damage.status_##slot##_strength=1.f; \
  if(api->write(row,&damage,sizeof damage))api->log(mod,"EXOLAB CHEMICAL: could not append Acid Storm"); \
  return; \
 }
 ML_ADD_ACID(1)
 ML_ADD_ACID(2)
 ML_ADD_ACID(3)
 ML_ADD_ACID(4)
#undef ML_ADD_ACID
 api->log(mod,"EXOLAB CHEMICAL: donor already uses all status slots");
}
static const char *const ml_tesla_components[]={
 "WeaponDataComponentData","ArcWeaponComponentData","WeaponChargeComponentData",NULL
};
static const char *const ml_rail_components[]={
 "WeaponDataComponentData","ProjectileWeaponComponentData","WeaponChargeComponentData",
 "WeaponMagazineComponentData","WeaponReloadComponentData",NULL
};
static const char *const ml_chemical_components[]={
 "WeaponDataComponentData","SprayWeaponComponentData","WeaponMagazineComponentData","HealthComponentData",NULL
};
static const char *const ml_howitzer_components[]={
 "WeaponDataComponentData","ProjectileWeaponComponentData","WeaponMagazineComponentData",
 "WeaponReloadComponentData",NULL
};
static const HfEntityPart ml_chemical_parts[]={
 {"SprayWeaponComponentData",HF_ENTITY_TX41_STERILIZER},
 {"WeaponDataComponentData",HF_ENTITY_TX41_STERILIZER},{0}
};
static const HfEntityPart ml_at_mount_health[]={
 {"HealthComponentData",MLA_LUMBERER_CANNON_R},{0}
};
static const char *const ml_rail_durable_components[]={
 "WeaponDataComponentData","ProjectileWeaponComponentData","WeaponChargeComponentData",
 "WeaponMagazineComponentData","WeaponReloadComponentData","HealthComponentData",NULL
};
static const char *const ml_howitzer_durable_components[]={
 "WeaponDataComponentData","ProjectileWeaponComponentData","WeaponMagazineComponentData",
 "WeaponReloadComponentData","HealthComponentData",NULL
};
static const char *const ml_at_durable_names[5][2]={
 {ML_EXPANSION_PATH "libertas_left/durable",ML_EXPANSION_PATH "libertas_right/durable"},
 {ML_EXPANSION_PATH "hehow120_left/durable",ML_EXPANSION_PATH "hehow120_right/durable"},
 {ML_EXPANSION_PATH "piledriver_left/durable",ML_EXPANSION_PATH "piledriver_right/durable"},
 {ML_EXPANSION_PATH "duam108_left/durable",ML_EXPANSION_PATH "duam108_right/durable"},
 {ML_EXPANSION_PATH "hsg121_left/durable",ML_EXPANSION_PATH "hsg121_right/durable"}
};
static HfRef ml_at_durable[MLA_COUNT];
static void ml_expansion_entity(HfEntity *entity,int feed){
 /* Keep the vanilla network component sets for charged and magazine-fed
    arms. A foreign Health or Reload component can invalidate their type. */
 switch(feed){
 case MLA_TESLA_FEED: entity->own_components=ml_tesla_components;break;
 case MLA_RAIL_FEED: entity->own_components=ml_rail_components;break;
 case MLA_CHEMICAL_FEED: entity->own_components=ml_chemical_components;entity->parts=ml_chemical_parts;break;
 case MLA_HSG_FEED:
 case MLA_AMC_FEED:
 case MLA_PILEDRIVER_FEED:
 case MLA_HOWITZER_FEED: entity->own_components=ml_howitzer_components;break;
 }
}

static uint32_t ml_shepherd_blast,ml_pacifier_round,ml_pacifier_impact,ml_pacifier_expiry;
static void ml_piledriver_types(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const HfDamage inert={sizeof inert,HF_DAMAGE_CQC20_BREACHING_HAMMER_MELEE,
                      ML_EXPANSION_PATH "piledriver_inert",1.f};
 const HfDamage impact={sizeof impact,HF_DAMAGE_CQC20_BREACHING_HAMMER_ABILITY,
                        ML_EXPANSION_PATH "piledriver_damage",1.f};
 ml_piledriver_inert=api->add_damage(mod,&inert);
 ml_piledriver_damage=api->add_damage(mod,&impact);
 const HfExplosion burst={.size=sizeof burst,.base=HF_EXPLOSION_DUMMY,
                          .name=ML_EXPANSION_PATH "piledriver_impact",.damage=ml_piledriver_damage};
 const HfProjectile blank={.size=sizeof blank,.base=ML_HOWITZER_BASTION_ROUND,
                           .name=ML_EXPANSION_PATH "piledriver_blank",.damage=ml_piledriver_inert};
 if(ml_piledriver_inert)ml_piledriver_round=api->add_projectile(mod,&blank);
 if(ml_piledriver_damage)ml_piledriver_impact=api->add_explosion(mod,&burst);
}

static void ml_piledriver_rows(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const uintptr_t blank_row=ml_piledriver_round?api->projectile_row(ml_piledriver_round):0;
 const uintptr_t inert_row=ml_piledriver_inert?api->damage_row(ml_piledriver_inert):0;
 const uintptr_t damage_row=ml_piledriver_damage?api->damage_row(ml_piledriver_damage):0;
 const uintptr_t impact_row=ml_piledriver_impact?api->explosion_row(ml_piledriver_impact):0;
 HfProjectileSettings blank;
 HfDamageInfo inert,damage;
 HfExplosionSettings impact;
 if(!blank_row || !inert_row || !damage_row || !impact_row ||
    api->read(blank_row,&blank,sizeof blank) || blank.type!=ml_piledriver_round ||
    api->read(inert_row,&inert,sizeof inert) || inert.id!=ml_piledriver_inert ||
    api->read(damage_row,&damage,sizeof damage) || damage.id!=ml_piledriver_damage ||
    api->read(impact_row,&impact,sizeof impact) || impact.damage!=ml_piledriver_damage)return;
 /* The native round handles chamber accounting. The tip strike handles damage. */
 inert=(HfDamageInfo){.id=ml_piledriver_inert};
 blank=(HfProjectileSettings){.type=ml_piledriver_round,.pellet_count=1,
                              .velocity=1.f,.lifetime=.01f,.damage=ml_piledriver_inert};
 damage.standard_damage=3000;
 damage.durable_damage=2200;
 damage.stagger=85u;
 for(unsigned i=0;i<4;i++)damage.armor_penetration[i]=7u;
 impact.inner_radius=1.20f;
 impact.outer_radius=2.10f;
 impact.shockwave_radius=2.10f;
 impact.shrapnel_count=0;
 ml_piledriver_ready=!api->write(inert_row,&inert,sizeof inert) &&
     !api->write(blank_row,&blank,sizeof blank) && !api->write(damage_row,&damage,sizeof damage) &&
     !api->write(impact_row,&impact,sizeof impact);
}

#include "ml_hsg_types.h"
static void ml_expansion_types(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const HfDamage chemical={sizeof chemical,ML_STERILIZER_DAMAGE,ML_EXPANSION_PATH "chemical_damage",5.f};
 const HfDamage rail={sizeof rail,HF_DAMAGE_RS422_RAILGUN,ML_EXPANSION_PATH "libertas_damage",ML_RAIL_BASE_DAMAGE_SCALE};
 const HfDamage micro_hit={sizeof micro_hit,HF_DAMAGE_EXO45_PATRIOT_EXOSUIT_LEFT_GUN_AND_1_OTHER,
                          ML_EXPANSION_PATH "micro_rocket_hit",.25f};
 const HfDamage micro_splash={sizeof micro_splash,HF_DAMAGE_EXO45_PATRIOT_EXOSUIT_SLOT_0_IMPACT,
                             ML_EXPANSION_PATH "micro_rocket_splash",.25f};
 ml_chemical_damage=api->add_damage(mod,&chemical);
 ml_rail_damage=api->add_damage(mod,&rail);
 const HfProjectile smoke={.size=sizeof smoke,.base=HF_PROJECTILE_AM23_EMS_MORTAR_SENTRY,
  .name=ML_EXPANSION_PATH "shepherd_smoke",.impact_explosion=HF_EXPLOSION_G3_SMOKE_DETONATION};
 ml_shepherd_round=api->add_projectile(mod,&smoke);
 ml_micro_hit=api->add_damage(mod,&micro_hit);
 ml_micro_splash=api->add_damage(mod,&micro_splash);
 const HfExplosion micro={.size=sizeof micro,.base=HF_EXPLOSION_EXO45_PATRIOT_EXOSUIT_SLOT_0_IMPACT,
                          .name=ML_EXPANSION_PATH "micro_rocket_blast"};
 ml_micro_blast=api->add_explosion(mod,&micro);
 const HfProjectile rocket={.size=sizeof rocket,.base=HF_PROJECTILE_EXO45_PATRIOT_EXOSUIT_SLOT_0,
                            .name=ML_EXPANSION_PATH "micro_rocket",.damage=ml_micro_hit,.impact_explosion=ml_micro_blast};
 if(ml_micro_hit && ml_micro_splash && ml_micro_blast)ml_micro_round=api->add_projectile(mod,&rocket);
 const HfProjectile rail_round={.size=sizeof rail_round,.base=ML_RAIL_NATIVE_ROUND,
                                 .name=ML_EXPANSION_PATH "libertas_round",.damage=ml_rail_damage};
 /* Keep the tank shell's collision and visuals, with a private copy of
    the actual 120 mm impact effect and the Howitzer's wider blast. */
 const HfDamage shell_hit={sizeof shell_hit,HF_DAMAGE_TD220_BASTION_MK_XVI_ATTACH_TANK_GUN,ML_EXPANSION_PATH "hehow_direct",1.f};
 const HfDamage shell_splash={sizeof shell_splash,HF_DAMAGE_ORBITAL_120MM_HE_BARRAGE_SHELL_IMPACT,ML_EXPANSION_PATH "hehow_splash",1.f};
 ml_howitzer_hit=api->add_damage(mod,&shell_hit);
 ml_howitzer_splash=api->add_damage(mod,&shell_splash);
 const HfExplosion howitzer={.size=sizeof howitzer,.base=HF_EXPLOSION_ORBITAL_120MM_HE_BARRAGE_SHELL_IMPACT,
  .name=ML_EXPANSION_PATH "howitzer_blast",.damage=ml_howitzer_splash,
  .inner_radius=10.f,.outer_radius=25.f,.shockwave_radius=30.f};
 if(ml_howitzer_splash)ml_howitzer_blast=api->add_explosion(mod,&howitzer);
 const HfProjectile shell={.size=sizeof shell,.base=ML_HOWITZER_BASTION_ROUND,
  .name=ML_EXPANSION_PATH "howitzer_shell",.damage=ml_howitzer_hit,.impact_explosion=ml_howitzer_blast};
 if(ml_rail_damage)ml_rail_round=api->add_projectile(mod,&rail_round);
 if(ml_howitzer_blast && ml_howitzer_hit)ml_howitzer_round=api->add_projectile(mod,&shell);
 const HfExplosion smoke_blast={.size=sizeof smoke_blast,.base=HF_EXPLOSION_G3_SMOKE_DETONATION,
  .name=ML_EXPANSION_PATH "shepherd_smoke_blast"};
 const HfExplosion ems_impact={.size=sizeof ems_impact,.base=HF_EXPLOSION_AM23_EMS_MORTAR_SENTRY_IMPACT,
  .name=ML_EXPANSION_PATH "pacifier_impact"};
 const HfExplosion ems_expiry={.size=sizeof ems_expiry,.base=HF_EXPLOSION_AM23_EMS_MORTAR_SENTRY_EXPIRY,
  .name=ML_EXPANSION_PATH "pacifier_expiry"};
 ml_shepherd_blast=api->add_explosion(mod,&smoke_blast);
 ml_pacifier_impact=api->add_explosion(mod,&ems_impact);
 ml_pacifier_expiry=api->add_explosion(mod,&ems_expiry);
 const HfProjectile ems={.size=sizeof ems,.base=HF_PROJECTILE_AM23_EMS_MORTAR_SENTRY,
  .name=ML_EXPANSION_PATH "pacifier_shell",.impact_explosion=ml_pacifier_impact,.expiry_explosion=ml_pacifier_expiry};
 if(ml_pacifier_impact && ml_pacifier_expiry)ml_pacifier_round=api->add_projectile(mod,&ems);
 ml_piledriver_types(mod);
 const HfDamage amc={sizeof amc,HF_DAMAGE_APW1_ANTIMATERIEL_RIFLE,ML_EXPANSION_PATH "amc_damage",1.f};
 ml_amc_damage=api->add_damage(mod,&amc);
 const HfProjectile amc_round={.size=sizeof amc_round,.base=HF_PROJECTILE_APW1_ANTIMATERIEL_RIFLE,
   .name=ML_EXPANSION_PATH "amc_round",.damage=ml_amc_damage};
 if(ml_amc_damage)ml_amc_projectile=api->add_projectile(mod,&amc_round);
 hsg_types(mod);
}

static int ml_expansion_native_round(HfMod *mod,uint32_t id,HfProjectileSettings *out){
 HfFn_ProjectileInfoOf lookup=hf_fn_ProjectileInfoOf(mod);
 uintptr_t row=id && lookup?(uintptr_t)lookup(id):0;
 return row && !HF_API(mod)->read(row,out,sizeof *out) && out->type==id;
}

static void ml_expansion_rows(HfMod *mod){
 ml_rail_adjusted=0;
 const HfApi *api=HF_API(mod);
 ml_chemical_acid(mod);
 ml_piledriver_rows(mod);
 HfProjectileSettings hsg_visual;
 int has_fx=ml_expansion_native_round(mod,HSG_FLAK_VISUAL,&hsg_visual) &&
            (hsg_visual.spawn_effect || hsg_visual.flight_effect);
 if(!has_fx)has_fx=ml_expansion_native_round(mod,HF_PROJECTILE_AR23_LIBERATOR,&hsg_visual) && hsg_visual.spawn_effect;
 hsg_ready=hsg_rows(mod,has_fx?&hsg_visual:NULL);
 const uintptr_t amc_row=ml_amc_damage?api->damage_row(ml_amc_damage):0;
 HfDamageInfo amc;
 HfProjectileSettings amc_round;
 const uintptr_t amc_projectile_row=ml_amc_projectile?api->projectile_row(ml_amc_projectile):0;
 if(amc_row && amc_projectile_row && !api->read(amc_projectile_row,&amc_round,sizeof amc_round) &&
    amc_round.type==ml_amc_projectile && amc_round.damage==ml_amc_damage &&
    !api->read(amc_row,&amc,sizeof amc) && amc.id==ml_amc_damage){
  amc.standard_damage=950;
  amc.durable_damage=760;
  amc.armor_penetration[0]=6;
  amc.armor_penetration[1]=6;
  amc.armor_penetration[2]=5;
  amc.armor_penetration[3]=3;
  /* The rifle's projectile-borne muzzle effect is oriented for a handheld rifle. */
  amc_round.spawn_effect=0;
  amc_round.flight_effect=0;
  ml_amc_ready=!api->write(amc_row,&amc,sizeof amc) &&
               !api->write(amc_projectile_row,&amc_round,sizeof amc_round);
 }
 HfProjectileSettings stock;
 const uintptr_t smoke=ml_shepherd_round?api->projectile_row(ml_shepherd_round):0;
 ml_shepherd_ready=0;
 if(smoke && !api->read(smoke,&stock,sizeof stock) && stock.type==ml_shepherd_round &&
    stock.impact_explosion==HF_EXPLOSION_G3_SMOKE_DETONATION){
  stock.impact_explosion=stock.expiry_explosion=ml_shepherd_blast?ml_shepherd_blast:HF_EXPLOSION_G3_SMOKE_DETONATION;
  stock.damage=0;
  ml_shepherd_ready=!api->write(smoke,&stock,sizeof stock);
 }
 HfExplosionSettings blast;
 const uintptr_t rocket=ml_micro_round?api->projectile_row(ml_micro_round):0;
 const uintptr_t splash=ml_micro_blast?api->explosion_row(ml_micro_blast):0;
 ml_micro_ready=0;
 if(rocket && splash && ml_micro_hit && ml_micro_splash &&
    ml_expansion_native_round(mod,HF_PROJECTILE_EXO45_PATRIOT_EXOSUIT_SLOT_0,&stock) &&
    stock.impact_explosion==HF_EXPLOSION_EXO45_PATRIOT_EXOSUIT_SLOT_0_IMPACT &&
    !api->read(splash,&blast,sizeof blast)){
  int scaled=blast.damage==ml_micro_splash;
  if(!scaled && blast.damage && blast.outer_radius>=0.f && blast.outer_radius<=100.f &&
     ml_arm_copy_damage(mod,ml_micro_splash,blast.damage,.25f)){
   blast.damage=ml_micro_splash;
   blast.inner_radius*=.25f;
   blast.outer_radius*=.25f;
   blast.shockwave_radius*=.25f;
   scaled=!api->write(splash,&blast,sizeof blast);
  }
  const uint32_t native_damage=stock.damage;
  const HfProjectileWeapon *commando=hf_record(mod,HF_ENTITY_MLS4X_COMMANDO,HfProjectileWeapon);
  HfProjectileSettings commando_round;
  if(commando && ml_expansion_native_round(mod,commando->projectile,&commando_round) &&
     commando_round.velocity>0.f && commando_round.velocity<2000.f &&
     commando_round.lifetime>0.f && commando_round.lifetime<120.f &&
     commando_round.damage==HF_DAMAGE_MLS4X_COMMANDO_AND_3_OTHERS &&
     commando_round.impact_explosion==HF_EXPLOSION_MLS4X_COMMANDO_IMPACT){
   /* Use the Commando projectile's flight presentation with the existing
      unguided EXO mount, collision and scaled impact payload. */
   stock.velocity=commando_round.velocity;
   stock.mass=commando_round.mass;
   stock.drag=commando_round.drag;
   stock.gravity=commando_round.gravity;
   stock.lifetime=commando_round.lifetime;
   stock.lifetime_variance=commando_round.lifetime_variance;
   stock.spawn_effect=commando_round.spawn_effect;
   stock.flight_effect=commando_round.flight_effect;
   const HfLoadoutPackage *package=hf_record(mod,HF_ENTITY_MLS4X_COMMANDO,HfLoadoutPackage);
   if(package && package->package)api->load_package(mod,package->package);
   api->log(mod,"EXOLAB MMLS: Commando round flight resources selected");
  }else api->log(mod,"EXOLAB MMLS: Commando projectile unavailable; using Patriot flight resources");
  stock.type=ml_micro_round;
  stock.damage=ml_micro_hit;
  stock.impact_explosion=ml_micro_blast;
  ml_micro_ready=scaled && ml_arm_copy_damage(mod,ml_micro_hit,native_damage,.25f) &&
                 !api->write(rocket,&stock,sizeof stock);
 }
 ml_howitzer_ready=0;
 const uintptr_t howitzer=ml_howitzer_round?api->projectile_row(ml_howitzer_round):0;
 if(!howitzer || api->read(howitzer,&stock,sizeof stock) || stock.type!=ml_howitzer_round ||
    stock.damage!=ml_howitzer_hit || !ml_howitzer_hit || !api->damage_row(ml_howitzer_hit) || !api->damage_row(ml_howitzer_splash) ||
    stock.impact_explosion!=ml_howitzer_blast || !api->explosion_row(ml_howitzer_blast)){
  api->log(mod,"EXOLAB HOWITZER: private 120 mm shell could not be verified");
  return;
 }
 stock.pellet_count=1;
 stock.velocity=55.f;
 /* Match the stock grenade launcher's clearance before the shell can detonate. */
 stock.arming_distance=7.f;
 stock.ricochets=0u;
 if(!(stock.gravity>0.f))stock.gravity=1.f;
 if(stock.lifetime<10.f)stock.lifetime=10.f;
 ml_howitzer_ready=!api->write(howitzer,&stock,sizeof stock);
 api->log(mod,"EXOLAB HOWITZER: Bastion ballistic, 120 mm payload=%u ready=%d",
          stock.impact_explosion,ml_howitzer_ready);
}

static uint32_t ml_expansion_rail_round(HfMod *mod,uint32_t native_type){
 const HfApi *api=HF_API(mod);
 uintptr_t target=ml_rail_round?api->projectile_row(ml_rail_round):0;
 uintptr_t damage_row=ml_rail_damage?api->damage_row(ml_rail_damage):0;
 HfProjectileSettings round;
 HfDamageInfo damage;
 if(!target || !damage_row || native_type!=ML_RAIL_NATIVE_ROUND ||
    api->read(target,&round,sizeof round) || round.type!=ml_rail_round ||
    round.damage!=ml_rail_damage ||
    api->read(damage_row,&damage,sizeof damage) || damage.id!=ml_rail_damage)return 0;
 if(ml_rail_adjusted)return ml_rail_round;
 for(unsigned i=0;i<4;i++)if(damage.armor_penetration[i]<10u)damage.armor_penetration[i]++;
 if(damage.stagger<50u)damage.stagger=50u;
 if(api->write(damage_row,&damage,sizeof damage))return 0;
 ml_rail_adjusted=1;
 return ml_rail_round;
}

static void ml_expansion_mag_projectile(HfWeaponMagazine *magazine,uint32_t native,uint32_t replacement){
 if(magazine->first_projectile==native)magazine->first_projectile=replacement;
 for(unsigned i=0;i<32;i++)if(magazine->pattern[i]==native)magazine->pattern[i]=replacement;
}

static int ml_expansion_configure(HfMod *mod,MlArsenalDef *arm){
 const HfApi *api=HF_API(mod);
 const int feed=arm->ammo_type;
 HfWeaponMagazine *mag=hf_record(mod,arm->entity,HfWeaponMagazine);
 const HfWeaponMagazine *stock_mag=hf_record(mod,arm->base,HfWeaponMagazine);
 HfProjectileWeapon *weapon=hf_record(mod,arm->entity,HfProjectileWeapon);
 const HfProjectileWeapon *stock=hf_record(mod,arm->base,HfProjectileWeapon);
 if(feed==MLA_TESLA_FEED || feed==MLA_RAIL_FEED){
  HfWeaponCharge *charge=hf_record(mod,arm->entity,HfWeaponCharge);
  const HfWeaponCharge *donor=hf_record(mod,arm->base,HfWeaponCharge);
  if(!charge || charge==donor || !(charge->level_2>0.f && charge->level_2<30.f))return ml_arm_refuse(arm,"Charge record missing, shared or outside the supported range.");
  static HfWeaponCharge baseline[MLA_COUNT];
  static uint64_t source[MLA_COUNT];
  const unsigned idx=(unsigned)(arm-ml_arsenal);
  if(idx>=MLA_COUNT)return 0;
  if(source[idx]!=arm->entity){baseline[idx]=*charge;source[idx]=arm->entity;}
  *charge=baseline[idx];
  charge->auto_fire_at_full=0;
  charge->explode_at_overcharge=0;
  charge->overcharge_explosion=0;
  charge->overcharge_limit_seconds=0.f;
  if(feed==MLA_TESLA_FEED){
   /* Keep the donor arc type and its charge-stage selectors paired.
      An ArcSettings type is not a generic ballistic projectile type. */
   const HfArcWeapon *arc=hf_record(mod,arm->base,HfArcWeapon);
   const HfArcWeapon *own_arc=hf_record(mod,arm->entity,HfArcWeapon);
   const HfUnit *model=hf_record(mod,arm->entity,HfUnit);
   if(!arc || !own_arc || arc==own_arc || !model || model->unit!=api->resource_hash(arm->model))return ml_arm_refuse(arm,"ARC-3 arc or model record could not be verified.");
   charge->damage_multiplier_min*=3.f;
   charge->damage_multiplier_overcharge*=3.f;
   charge->arc_distance_multiplier_min*=100.f/55.f;
   charge->arc_distance_multiplier_overcharge*=100.f/55.f;
   return 1;
  }
  charge->level_1*=1.65f;
  charge->level_2*=1.65f;
  charge->level_3*=1.65f;
  if(!weapon || stock==weapon || !mag || mag==stock_mag)return ml_arm_refuse(arm,"Railgun projectile or magazine record missing or shared.");
  const uint32_t original_type=weapon->projectile;
  uint32_t replacement=ml_expansion_rail_round(mod,ML_RAIL_NATIVE_ROUND);
  if(!replacement)return ml_arm_refuse(arm,"Private Railgun projectile unavailable. Check projectile overrides.");
  HfWeaponData *handling=hf_record(mod,arm->entity,HfWeaponData);
  const HfWeaponData *donor_handling=hf_record(mod,arm->base,HfWeaponData);
  if(handling && donor_handling && handling!=donor_handling){
   handling->horizontal_spread=.01f;
   handling->vertical_spread=.01f;
   handling->sway=.01f;
  }
  if(charge->level_1_projectile)charge->level_1_projectile=replacement;
  if(charge->level_2_projectile)charge->level_2_projectile=replacement;
  if(charge->level_3_projectile)charge->level_3_projectile=replacement;
  weapon->projectile=replacement;
  if(weapon->weapon_function_projectile_type==original_type)
   weapon->weapon_function_projectile_type=replacement;
  weapon->fire_node=(uint32_t)(api->resource_hash("muzzle")>>32);
  charge->damage_multiplier_overcharge=ML_RAIL_HIGH_CHARGE_DAMAGE;
  if(charge->damage_multiplier_min<1.5f)charge->damage_multiplier_min=1.5f;
  charge->penetration_multiplier_overcharge=ML_RAIL_HIGH_CHARGE_PENETRATION;
  weapon->infinite_ammo=0;
  ml_expansion_mag_projectile(mag,original_type,replacement);
  mag->capacity=ML_RAIL_CAPACITY;
  mag->chambered=0;
  mag->starting_magazines=mag->max_magazines=mag->magazines_from_supply=0;
  arm->base_capacity=mag->capacity;
  return 1;
 }
 if(!mag || mag==stock_mag)return ml_arm_refuse(arm,"Magazine missing or shared with the original weapon.");
 if(feed==MLA_CHEMICAL_FEED){
  uint32_t stride=0,donor_stride=0,damage=0;
  uintptr_t spray=api->component_record("SprayWeaponComponentData",arm->entity,&stride);
  uintptr_t donor=api->component_record("SprayWeaponComponentData",HF_ENTITY_TX41_STERILIZER,&donor_stride);
  if(!spray || !donor || spray==donor || stride!=ML_SPRAY_RECORD_BYTES || donor_stride!=stride ||
     api->read(spray+ML_SPRAY_DAMAGE_OFFSET,&damage,4) || !damage ||
     !ml_chemical_damage || !api->damage_row(ml_chemical_damage) ||
     api->write(spray+ML_SPRAY_DAMAGE_OFFSET,&ml_chemical_damage,4))return ml_arm_refuse(arm,"TX-41 spray damage changed or private spray record unavailable.");
  mag->capacity=2047u; /* native spray feed, replenished by the frame fuel adapter */
  arm->base_capacity=0;
  return 1;
 }
 if(!weapon || weapon==stock)return ml_arm_refuse(arm,"Projectile weapon record missing or shared with its donor.");
 if(feed==MLA_MICRO_ROCKET_FEED){
  const uint32_t original_type=weapon->projectile;
  if(original_type==ml_micro_round && ml_micro_ready){arm->base_capacity=mag->capacity;return 1;}
  if(!ml_micro_ready || !original_type ||
     !mag->capacity || mag->capacity>682u)return ml_arm_refuse(arm,"Patriot rocket type or magazine size changed. Check EXO-45 overrides.");
  mag->capacity=mag->capacity*3u;
  arm->base_capacity=mag->capacity;
  weapon->projectile=ml_micro_round;
  weapon->projectile_entity=0;
  if(weapon->weapon_function_projectile_type==original_type)
   weapon->weapon_function_projectile_type=ml_micro_round;
  ml_expansion_mag_projectile(mag,original_type,ml_micro_round);
  for(unsigned i=0;i<3;i++)weapon->fire_rate[i]*=3.f;
  return 1;
 }
 HfWeaponReload *reload=hf_record(mod,arm->entity,HfWeaponReload);
 const HfWeaponReload *donor_reload=hf_record(mod,arm->base,HfWeaponReload);
 const uint64_t mount_id=ml_private_mount(feed==MLA_HSG_FEED?MLA_AC_R:MLA_LUMBERER_CANNON_R);
 const HfProjectileWeapon *mounted=mount_id?hf_record(mod,mount_id,HfProjectileWeapon):NULL;
 const int pile=feed==MLA_PILEDRIVER_FEED,amc=feed==MLA_AMC_FEED,hsg=feed==MLA_HSG_FEED;
 if(hsg && !hsg_ready)return ml_arm_refuse(arm,"H/SG-121 private pellet or damage settings failed validation.");
 if(!(hsg?hsg_ready:amc?ml_amc_ready:pile?ml_piledriver_ready:ml_howitzer_ready) || !reload || reload==donor_reload ||
    !reload->ability || !mounted || mounted==weapon)return ml_arm_refuse(arm,"Private round, reload or firing record unavailable.");
 /* Use a mounted firing record on the magazine-fed entity. */
 *weapon=*mounted;
 const uint32_t projectile=hsg?hsg_round[0]:amc?ml_amc_projectile:pile?ml_piledriver_round:ml_howitzer_round;
 weapon->projectile=projectile;
 weapon->weapon_function_projectile_type=projectile;
 weapon->fire_node=(uint32_t)(api->resource_hash("muzzle")>>32);
 weapon->speed_multiplier=1.f;
 mag->magazine_type=0;
 mag->first_projectile=projectile;
 mag->capacity=hsg?3u:amc?4u:1u;
 mag->chambered=0;
 mag->starting_magazines=mag->max_magazines=hsg?24u:amc?12u:pile?ML_PILEDRIVER_RESERVE:ML_HOWITZER_RESERVE;
 mag->magazines_from_supply=6u;
 reload->duration=hsg?HSG_SECONDS:amc?ML_AMC_RELOAD_SECONDS:pile?ML_PILEDRIVER_RELOAD_SECONDS:ML_HOWITZER_RELOAD_SECONDS;
 reload->has_shared_deposit=0;
 if(pile || amc || hsg){
  for(unsigned i=0;i<32;i++)mag->pattern[i]=projectile;
  weapon->projectile_entity=0;
  weapon->muzzle_flash=(amc || hsg)?mounted->muzzle_flash:0;
  weapon->shockwave_type=0;
  weapon->use_faint_shockwave=0;
  weapon->ejection_effect=weapon->casing_effect=weapon->link_effect=0;
  weapon->casing_audio_event=0;
  weapon->use_midi_event_system=0;
  weapon->fire_loop_start_audio_event=weapon->fire_loop_stop_audio_event=0;
  weapon->fire_single_audio_event=weapon->fire_single_audio_event_mode4=weapon->fire_single_audio_event_mode7=0;
  weapon->audio_event_108=0;
  arm->base_capacity=mag->capacity;
  if(amc || hsg){
   HfWeaponData *handling=hf_record(mod,arm->entity,HfWeaponData);
   if(!handling || handling==hf_record(mod,arm->base,HfWeaponData))return ml_arm_refuse(arm,"Cannon handling record missing or shared.");
   if(hsg){
    const HfWeaponData *base=hf_record(mod,arm->base,HfWeaponData);
    if(!hsg_mount_handling(handling,base))return ml_arm_refuse(arm,"HSG private handling unavailable.");
    hsg_resources[arm->position==ML_W_POSITION_RIGHT]=arm->entity;
    const HfProjectileWeapon *flak=hf_record(mod,MLA_BREAKTHROUGH_FLAK_R,HfProjectileWeapon);
    if(flak && flak->muzzle_flash)weapon->muzzle_flash=flak->muzzle_flash;
    api->log(mod,"EXOLAB HSG FX: %s flash=%s",arm->id,flak && flak->muzzle_flash?"Breakthrough":"mounted fallback");
    weapon->fire_loop_camera_shake=0;
    weapon->spinup_time=0.f;
    weapon->fire_loop_camera_shake_radius[0]=weapon->fire_loop_camera_shake_radius[1]=0.f;
    api->log(mod,"EXOLAB HSG: %s mounted flash=%llu fire ability=%u->%u secondary=%u->%u",arm->id,
     (unsigned long long)weapon->muzzle_flash,base->fire_ability,handling->fire_ability,base->fire_ability_2,handling->fire_ability_2);
   }
   handling->horizontal_spread=hsg?.01f:6.f;
   handling->vertical_spread=hsg?.01f:6.f;
   handling->sway=hsg?0.f:1.25f;
   for(unsigned i=0;i<3;i++)weapon->fire_rate[i]=hsg?150.f:90.f;
  }
  return 1;
 }
 const HfProjectileWeapon *artillery=hf_record(mod,HF_ENTITY_SEAF_ARTILLERY,HfProjectileWeapon);
 if(artillery && artillery->fire_single_audio_event){
  weapon->fire_single_audio_event=artillery->fire_single_audio_event;
  api->log(mod,"EXOLAB HOWITZER: SEAF firing event=%u",weapon->fire_single_audio_event);
 }
 arm->base_capacity=1u;
 return 1;
}
#endif
