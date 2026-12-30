#ifndef EXOLAB_ML_NEW_ARM_SETUP_H
#define EXOLAB_ML_NEW_ARM_SETUP_H

enum { ML_LUMBERER_ROUND=110u, ML_GATER_AUTOCANNON_ROUND=120u, ML_EAGLE_ROAR_CAPACITY=500u };
enum { ML_LAS98_BEAM=1u, ML_SICKLE_BOLT=149u };
#define ML_GLADIUS_RPM 1500.f
#define ML_GUILLOTINE_HEAT_PER_SEC 12.f
#define ML_GLADIUS_HEAT_PER_SEC 16.f
/* Build 25480438: the beam and projectile schemas store their native
 * firing-node pose limits in separate records. Both angles are in degrees. */
enum { ML_BEAM_FIRENODE_POSE_LIMIT=0x0c, ML_PROJECTILE_FIRENODE_POSE_LIMIT=0x30 };
static uint32_t ml_suffrage_round,ml_suffrage_blast;
static uint32_t ml_guillotine_beam,ml_guillotine_damage;
static uint32_t ml_gladius_round,ml_gladius_damage;
static int ml_gladius_ready;
static HfFn_WeaponHeatRecord ml_guillotine_record_next;
static int ml_suffrage_ready,ml_guillotine_beam_ready;
static HfFn_WeaponHeatStep ml_guillotine_heat_next;

#include "ml_mgl33.h"

static void ml_new_arm_types(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const HfDamage primary={sizeof primary,HF_DAMAGE_G7_PINEAPPLE_DETONATION,ML_NEW_ARM_ASSET "mgl33_primary",2.f};
 const HfDamage fragment={sizeof fragment,HF_DAMAGE_G7_PINEAPPLE_DETONATION_SHRAPNEL_EXPIRY,ML_NEW_ARM_ASSET "mgl33_fragment",2.5f};
 ml_mgl_primary=api->add_damage(mod,&primary);
 ml_mgl_fragment=api->add_damage(mod,&fragment);
 const HfExplosion child_blast={.size=sizeof child_blast,.base=HF_EXPLOSION_G7_PINEAPPLE_DETONATION_SHRAPNEL_EXPIRY,
  .name=ML_NEW_ARM_ASSET "mgl33_child_blast",.damage=ml_mgl_fragment};
 if(ml_mgl_fragment)ml_mgl_child_blast=api->add_explosion(mod,&child_blast);
 const HfProjectile child_round={.size=sizeof child_round,.base=ML_MGL_CHILD_BASE,
  .name=ML_NEW_ARM_ASSET "mgl33_child",.impact_explosion=ml_mgl_child_blast,.expiry_explosion=ml_mgl_child_blast};
 if(ml_mgl_child_blast)ml_mgl_child=api->add_projectile(mod,&child_round);
 const HfExplosion cluster={.size=sizeof cluster,.base=HF_EXPLOSION_G7_PINEAPPLE_DETONATION,
  .name=ML_NEW_ARM_ASSET "mgl33_cluster",.damage=ml_mgl_primary};
 if(ml_mgl_primary && ml_mgl_child)ml_mgl_cluster=api->add_explosion(mod,&cluster);
#ifdef EXOLAB_TRACE_MGL
 if(ml_mgl_cluster && hf_on_explosion(mod,ml_mgl_observe,NULL,0))
  api->log(mod,"EXOLAB MGL-33: detonation counter unavailable");
#endif
 const HfProjectile grenade={.size=sizeof grenade,.base=HF_PROJECTILE_GL28_BELTFED_GRENADE_LAUNCHER,
  .name=ML_NEW_ARM_ASSET "mgl33_grenade",.expiry_explosion=ml_mgl_cluster};
 if(ml_mgl_cluster)ml_mgl_round=api->add_projectile(mod,&grenade);
 const HfDamage direct={sizeof direct,HF_DAMAGE_EXO51_LUMBERER_EXOSUIT_RIGHT_GUN,
                        ML_NEW_ARM_ASSET "suffrage_impact",.55f};
 const HfDamage blast={sizeof blast,HF_DAMAGE_EAT12_ANTITANK_EMPLACEMENT_AND_1_OTHER,
                       ML_NEW_ARM_ASSET "suffrage_splash",.60f};
 uint32_t hit=api->add_damage(mod,&direct);
 uint32_t splash=api->add_damage(mod,&blast);
 const HfExplosion explosion={
  .size=sizeof explosion,.base=HF_EXPLOSION_AAC8_AUTOCANNON_SENTRY_IMPACT,
  .name=ML_NEW_ARM_ASSET "suffrage_blast",.damage=splash,.inner_radius=1.5f,.outer_radius=3.f,
  .shockwave_radius=3.5f
 };
 ml_suffrage_blast=api->add_explosion(mod,&explosion);
 if(hit && ml_suffrage_blast && splash){
  const HfProjectile projectile={
   .size=sizeof projectile,.base=ML_GATER_AUTOCANNON_ROUND,
   .name=ML_NEW_ARM_ASSET "suffrage_shell",.damage=hit,.impact_explosion=ml_suffrage_blast
  };
  ml_suffrage_round=api->add_projectile(mod,&projectile);
 }
 const HfDamage pulse_damage={sizeof pulse_damage,HF_DAMAGE_LAS16_SICKLE_AND_1_OTHER,
                               ML_NEW_ARM_ASSET "gladius_damage",1.f};
 ml_gladius_damage=api->add_damage(mod,&pulse_damage);
 if(ml_gladius_damage){
  const HfProjectile pulse={.size=sizeof pulse,.base=ML_SICKLE_BOLT,
                            .name=ML_NEW_ARM_ASSET "gladius_bolt",.damage=ml_gladius_damage};
  ml_gladius_round=api->add_projectile(mod,&pulse);
 }
 const HfDamage beam_damage={sizeof beam_damage,HF_DAMAGE_ALAS98_LASER_SENTRY_AND_1_OTHER,
                              ML_NEW_ARM_ASSET "guillotine_damage",3.f};
 ml_guillotine_damage=api->add_damage(mod,&beam_damage);
 if(ml_guillotine_damage){
  const HfBeam beam={.size=sizeof beam,.base=ML_LAS98_BEAM,
                     .name=ML_NEW_ARM_ASSET "guillotine_beam",.damage=ml_guillotine_damage};
  ml_guillotine_beam=api->add_beam(mod,&beam);
 }
}

static int ml_arm_copy_damage(HfMod *mod,uint32_t to,uint32_t from,float scale){
 const HfApi *api=HF_API(mod);
 HfFn_DamageInfoOf lookup=hf_fn_DamageInfoOf(mod);
 uintptr_t source=lookup?(uintptr_t)lookup(from):0;
 uintptr_t target=api->damage_row(to);
 HfDamageInfo damage;
 if(!target || !source || source==target || !from ||
    api->read(source,&damage,sizeof damage) || damage.id!=from ||
    damage.standard_damage<0 || damage.standard_damage>1000000 ||
    damage.durable_damage<0 || damage.durable_damage>1000000)return 0;
 damage.id=to;
 damage.standard_damage=(int32_t)(damage.standard_damage*scale+.5f);
 damage.durable_damage=(int32_t)(damage.durable_damage*scale+.5f);
 return api->write(target,&damage,sizeof damage)==0;
}

static void ml_new_arm_projectiles_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 const HfApi *api=HF_API(mod);
 ml_mgl_ready=ml_mgl_prepare(mod);
 ml_suffrage_ready=ml_suffrage_round && ml_suffrage_blast &&
  api->projectile_row(ml_suffrage_round) && api->explosion_row(ml_suffrage_blast);
 const uint32_t medium[]={3u,3u,3u};
 HfDamageInfo damage;
 HfProjectileSettings bolt;
 uintptr_t damage_row=ml_gladius_damage?api->damage_row(ml_gladius_damage):0;
 uintptr_t bolt_row=ml_gladius_round?api->projectile_row(ml_gladius_round):0;
 ml_gladius_ready=damage_row && bolt_row &&
  !api->read(damage_row,&damage,sizeof damage) && damage.id==ml_gladius_damage &&
  !api->read(bolt_row,&bolt,sizeof bolt) && bolt.type==ml_gladius_round && bolt.damage==ml_gladius_damage &&
  !api->write(damage_row+offsetof(HfDamageInfo,armor_penetration),medium,sizeof medium);
 api->log(mod,"EXOLAB GLADIUS: Sickle bolt=%u private=%u AP3 damage=%u ready=%d",
          ML_SICKLE_BOLT,ml_gladius_round,ml_gladius_damage,ml_gladius_ready);
 api->log(mod,"EXOLAB SUFFRAGE: projectile=%u blast=%u ready=%d",
          ml_suffrage_round,ml_suffrage_blast,ml_suffrage_ready);
}

static int ml_guillotine_configure(HfMod *mod,const MlArsenalDef *arm){
 const HfApi *api=HF_API(mod);
 const HfBeamWeapon *donor=hf_record(mod,HF_ENTITY_LAS98_LASER_CANNON,HfBeamWeapon);
 HfBeamWeapon *own=hf_record(mod,arm->entity,HfBeamWeapon);
 const HfWeaponHeat *donor_heat=hf_record(mod,HF_ENTITY_LAS98_LASER_CANNON,HfWeaponHeat);
 HfWeaponHeat *heat=hf_record(mod,arm->entity,HfWeaponHeat);
 uint32_t type=0;
 float donor_limit=0.f,own_limit=0.f;
 if(!ml_guillotine_beam || !donor || !own || donor==own ||
    !donor_heat || !heat || donor_heat==heat ||
    !(donor_heat->charge_gain_per_second>0.f && donor_heat->firing_charge>0.f) ||
    api->read((uintptr_t)donor,&type,sizeof type) || type!=ML_LAS98_BEAM)return ml_arm_refuse(arm,"LAS-98 beam or heat settings invalid. Check Laser Cannon edits.");
 const uintptr_t limit_address=(uintptr_t)own+ML_BEAM_FIRENODE_POSE_LIMIT;
 if(api->read((uintptr_t)donor+ML_BEAM_FIRENODE_POSE_LIMIT,&donor_limit,sizeof donor_limit) ||
    api->read(limit_address,&own_limit,sizeof own_limit) ||
    !(donor_limit>=0.f && donor_limit<=180.f) || (own_limit!=donor_limit && own_limit!=0.f)){
  api->log(mod,"EXOLAB GUILLOTINE: %s fire node limit layout could not be verified",arm->id);
  return ml_arm_refuse(arm,"LAS-98 firing angle differs from the expected layout.");
 }
 if(!ml_guillotine_beam_ready){
  HfFn_BeamInfoOf lookup=hf_fn_BeamInfoOf(mod);
  uintptr_t source=lookup?(uintptr_t)lookup(type):0;
  uintptr_t target=api->beam_row(ml_guillotine_beam);
  HfBeamSettings native,private;
  if(!source || !target || source==target ||
     api->read(source,&native,sizeof native) || api->read(target,&private,sizeof private) ||
     private.damage!=ml_guillotine_damage ||
     !ml_arm_copy_damage(mod,ml_guillotine_damage,native.damage,3.f))return ml_arm_refuse(arm,"Laser Cannon beam damage could not be copied safely.");
  ml_guillotine_beam_ready=1;
 }
 const float locked_to_muzzle=0.f;
 if(api->write(limit_address,&locked_to_muzzle,sizeof locked_to_muzzle) ||
    api->write((uintptr_t)own,&ml_guillotine_beam,sizeof ml_guillotine_beam))return ml_arm_refuse(arm,"Private beam or firing angle could not be applied.");
 heat->heat_per_shot=0.f;
 heat->heat_per_second=0.f;
 heat->charge_gain_per_second=donor_heat->charge_gain_per_second*.5f;
 api->log(mod,"EXOLAB GUILLOTINE: %s LAS-98 beam=%u private=%u damage=%u fire_node_limit=%.1f->0.0 deg",
          arm->id,type,ml_guillotine_beam,ml_guillotine_damage,(double)donor_limit);
 return 1;
}

static int ml_gladius_configure(HfMod *mod,MlArsenalDef *arm){
 const HfApi *api=HF_API(mod);
 const HfProjectileWeapon *donor=hf_record(mod,HF_ENTITY_LAS16_SICKLE,HfProjectileWeapon);
 const HfWeaponHeat *donor_heat=hf_record(mod,HF_ENTITY_LAS16_SICKLE,HfWeaponHeat);
 HfProjectileWeapon *projectile=hf_record(mod,arm->entity,HfProjectileWeapon);
 HfWeaponHeat *heat=hf_record(mod,arm->entity,HfWeaponHeat);
 if(!ml_gladius_ready)return ml_arm_refuse(arm,"Private Sickle bolt or AP3 damage record failed validation.");
 if(!ml_guillotine_record_next || !ml_guillotine_heat_next)return ml_arm_refuse(arm,"Weapon heat hook unavailable. Check HellForge and weapon hooks.");
 if(!donor || donor->projectile!=ML_SICKLE_BOLT)return ml_arm_refuse(arm,"LAS-16 Sickle projectile changed or missing. Restore projectile 149.");
 if(!projectile || projectile==donor)return ml_arm_refuse(arm,"Sickle firing record missing or shared.");
 if(
    !heat || !donor_heat || heat==donor_heat ||
    !(donor_heat->firing_charge>0.f && donor_heat->charge_gain_per_second>0.f))return ml_arm_refuse(arm,"Sickle heat record shared, missing or has invalid charge values.");
 const uintptr_t limit_address=(uintptr_t)projectile+ML_PROJECTILE_FIRENODE_POSE_LIMIT;
 float donor_limit,own_limit;
 const float locked_to_muzzle=0.f;
 if(api->read((uintptr_t)donor+ML_PROJECTILE_FIRENODE_POSE_LIMIT,&donor_limit,sizeof donor_limit) ||
    api->read(limit_address,&own_limit,sizeof own_limit) ||
    !(donor_limit>=0.f && donor_limit<=180.f) || (own_limit!=donor_limit && own_limit!=0.f) ||
    api->write(limit_address,&locked_to_muzzle,sizeof locked_to_muzzle)){
  api->log(mod,"EXOLAB GLADIUS: %s projectile fire node limit unavailable",arm->id);
 }else api->log(mod,"EXOLAB GLADIUS: %s fire_node_limit=%.1f->0.0 deg",arm->id,(double)donor_limit);
 projectile->projectile=ml_gladius_round;
 /* The model provides attach_muzzle, so preserve the Sickle firing node. */
 for(unsigned i=0;i<3;i++)if(donor->fire_rate[i]>0.f)projectile->fire_rate[i]=ML_GLADIUS_RPM;
 /* Keep native charge, sound and shot processing. The Frame owns heat storage. */
 if(donor_heat->level_1_projectile)heat->level_1_projectile=ml_gladius_round;
 if(donor_heat->level_2_projectile)heat->level_2_projectile=ml_gladius_round;
 if(donor_heat->level_3_projectile)heat->level_3_projectile=ml_gladius_round;
 heat->heat_per_shot=0.f;
 heat->heat_per_second=0.f;
 heat->starting=heat->from_supply=heat->spare=0;
 arm->base_capacity=0;
 HF_API(mod)->log(mod,"EXOLAB GLADIUS: %s Sickle heat feed, bolt=%u rate=%.0f charge=%.1f/%.1f node=%08x",
                  arm->id,ml_gladius_round,(double)projectile->fire_rate[1],
                  (double)heat->firing_charge,(double)heat->charge_gain_per_second,projectile->fire_node);
 return 1;
}

static int ml_is_plasma_repeater(const MlArsenalDef *arm){
 return ml_equal(arm->model,ML_REPEATER_LEFT) || ml_equal(arm->model,ML_REPEATER_RIGHT);
}

static int ml_plasma_repeater_configure(HfMod *mod,MlArsenalDef *arm,HfWeaponMagazine *mag){
 const HfApi *api=HF_API(mod);
 const HfProjectileWeapon *scorcher=hf_record(mod,HF_ENTITY_PLAS1_SCORCHER,HfProjectileWeapon);
 const HfProjectileWeapon *cannon=hf_record(mod,arm->base,HfProjectileWeapon);
 HfProjectileWeapon *projectile=hf_record(mod,arm->entity,HfProjectileWeapon);
 if(!scorcher || !cannon || !projectile || projectile==cannon || projectile==scorcher ||
    !scorcher->projectile || scorcher->projectile_entity)return ml_arm_refuse(arm,"Scorcher projectile missing or incompatible with the mounted cannon.");
 const uint32_t bolt=scorcher->projectile;
 HfFn_ProjectileInfoOf lookup=hf_fn_ProjectileInfoOf(mod);
 const uintptr_t row=lookup?(uintptr_t)lookup(bolt):0;
 uint32_t live_type=0;
 if(!row || api->read(row,&live_type,sizeof live_type) || live_type!=bolt)return ml_arm_refuse(arm,"Scorcher projectile ID could not be verified.");
 /* Leave the native mount, recoil and muzzle selection in the Emancipator
  * layout. Its chamber, alternate mode and any patterned rounds all fire plasma. */
 projectile->projectile=bolt;
 projectile->projectile_entity=0;
 projectile->infinite_ammo=0;
 projectile->ejection_effect=projectile->casing_effect=projectile->link_effect=0;
 projectile->casing_impact_type=projectile->casing_audio_event=projectile->casing_playbacks=0;
 projectile->weapon_function_projectile_type=bolt;
 projectile->speed_multiplier=scorcher->speed_multiplier;
 for(unsigned i=0;i<3;i++)projectile->fire_rate[i]=500.f;
 mag->first_projectile=bolt;
 for(unsigned i=0;i<sizeof mag->pattern/sizeof mag->pattern[0];i++)
  if(mag->pattern[i])mag->pattern[i]=bolt;
 mag->capacity=100u;
 mag->starting_magazines=mag->max_magazines=mag->magazines_from_supply=0;
 arm->base_capacity=mag->capacity;
 api->log(mod,"EXOLAB PLASMA REPEATER: %s Scorcher projectile=%u RPM=500 recharge capacity=%u",
          arm->id,bolt,arm->base_capacity);
 return 1;
}

static int ml_new_ballistic_configure(HfMod *mod,MlArsenalDef *arm,HfWeaponMagazine *mag){
 int suffrage=ml_equal(arm->model,ML_NEW_ARM_ASSET "suffrage_left") ||
              ml_equal(arm->model,ML_NEW_ARM_ASSET "suffrage_right");
 int eagle=ml_equal(arm->model,ML_NEW_ARM_ASSET "eagle_roar_left") ||
           ml_equal(arm->model,ML_NEW_ARM_ASSET "eagle_roar_right");
 if(ml_equal(arm->model,ML_NEW_ARM_ASSET "mgl3_left") ||
    ml_equal(arm->model,ML_NEW_ARM_ASSET "mgl3_right"))return ml_mgl_configure(mod,arm,mag);
 if(ml_is_plasma_repeater(arm))return ml_plasma_repeater_configure(mod,arm,mag);
 if(!suffrage && !eagle)return 1;
 HfProjectileWeapon *projectile=hf_record(mod,arm->entity,HfProjectileWeapon);
 const HfProjectileWeapon *stock=hf_record(mod,arm->base,HfProjectileWeapon);
 HfWeaponData *data=hf_record(mod,arm->entity,HfWeaponData);
 if(suffrage && !ml_suffrage_ready)return ml_arm_refuse(arm,"Private Suffrage projectile or explosion failed validation.");
 if(suffrage && stock && stock->projectile!=ML_LUMBERER_ROUND)return ml_arm_refuse(arm,"EXO-51 cannon round changed. Check Lumberer projectile overrides.");
 if(!projectile || !stock || projectile==stock ||
    !data || data==hf_record(mod,arm->base,HfWeaponData) ||
    (suffrage && (!ml_suffrage_ready || stock->projectile!=ML_LUMBERER_ROUND)))return ml_arm_refuse(arm,"Cannon firing or handling record missing or shared.");
 mag->capacity=suffrage?100u:ML_EAGLE_ROAR_CAPACITY;
 arm->base_capacity=mag->capacity;
 projectile->projectile=suffrage?ml_suffrage_round:HF_PROJECTILE_TD110_MAELSTROM_ATTACH_TANK_GUN;
 for(unsigned i=0;i<3;i++)projectile->fire_rate[i]=suffrage?200.f:2500.f;
 if(eagle)data->horizontal_spread=data->vertical_spread=90.f;
 return 1;
}

#endif
