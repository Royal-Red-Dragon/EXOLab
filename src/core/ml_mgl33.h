#ifndef EXOLAB_MGL33_H
#define EXOLAB_MGL33_H
static uint32_t ml_mgl_round,ml_mgl_cluster;
static uint32_t ml_mgl_primary,ml_mgl_fragment,ml_mgl_child_blast,ml_mgl_child;
enum {ML_MGL_CHILD_LIMIT=4,ML_MGL_CHILD_BASE=210};
/* Build 25480438, HellForge refs.c REF_SHRAPNEL_PROJECTILE. */
_Static_assert(offsetof(HfExplosionSettings,_unknown_54)==84 && offsetof(HfExplosionSettings,shrapnel_count)==80,"cluster layout");
#ifdef EXOLAB_TRACE_MGL
static uint32_t ml_mgl_detonations;
static void ml_mgl_observe(HfMod *mod,const HfExplosionEvent *event,void *unused){
 if(!event || !ml_mgl_cluster || event->type!=ml_mgl_cluster)return;
 unsigned n=__atomic_add_fetch(&ml_mgl_detonations,1u,__ATOMIC_RELAXED);
 if(n<=6 || !(n%6))
  HF_API(mod)->log(mod,"EXOLAB MGL-33: primary request #%u source=%u owner=%u",n,event->source,event->owner);
}
#endif
static int ml_mgl_cap_cluster(HfMod *mod){
 const HfApi *api=HF_API(mod);
 if(!ml_mgl_cluster || ml_mgl_cluster==HF_EXPLOSION_G7_PINEAPPLE_DETONATION)return 0;
 const uintptr_t addr=api->explosion_row(ml_mgl_cluster);
 uint32_t type=0;
 HfExplosionSettings blast;
 if(!addr || api->read(addr,&type,sizeof type) || type!=ml_mgl_cluster ||
    api->read(addr,&blast,sizeof blast) || !blast.shrapnel_count)return 0;
 uint32_t source=0;
 if(api->read(addr+offsetof(HfExplosionSettings,_unknown_54),&source,sizeof source))return 0;
 if(!ml_mgl_primary || blast.damage!=ml_mgl_primary || !ml_mgl_fragment ||
    !ml_mgl_child || ml_mgl_child==ML_MGL_CHILD_BASE || !ml_mgl_child_blast ||
    (source!=ML_MGL_CHILD_BASE && source!=ml_mgl_child)){
  api->log(mod,"EXOLAB MGL-33: unexpected cluster damage=%u child=%u",blast.damage,source);
  return 0;
 }
 HfProjectileSettings child;
 HfExplosionSettings payload;
 uintptr_t round=api->projectile_row(ml_mgl_child),explosion=api->explosion_row(ml_mgl_child_blast);
 uint32_t id=0;
 if(!round || !explosion || api->read(round,&child,sizeof child) || child.type!=ml_mgl_child ||
    child.impact_explosion!=ml_mgl_child_blast || child.expiry_explosion!=ml_mgl_child_blast ||
    api->read(explosion,&id,sizeof id) || id!=ml_mgl_child_blast ||
    api->read(explosion,&payload,sizeof payload) || payload.damage!=ml_mgl_fragment || payload.shrapnel_count)return 0;
 const uint32_t before=blast.shrapnel_count;
 const uint32_t pair[2]={before>ML_MGL_CHILD_LIMIT?ML_MGL_CHILD_LIMIT:before,ml_mgl_child};
 const uintptr_t field=addr+offsetof(HfExplosionSettings,shrapnel_count);
 uint32_t actual[2]={0};
 if(api->write(field,pair,sizeof pair) || api->read(field,actual,sizeof actual) ||
    actual[0]!=pair[0] || actual[1]!=pair[1])return 0;
 api->log(mod,"EXOLAB MGL-33: private Pineapple=%u bomblets=%u->%u child=%u damage=%u/%u",type,before,actual[0],actual[1],blast.damage,payload.damage);
 return 1;
}
static int ml_mgl_ready;
static const char *ml_mgl_problem;
static uint64_t ml_mgl_units[2];
#define ML_MGL_MUZZLE 747556395u
#define ML_MGL_RPM 900.f
_Static_assert(offsetof(HfProjectileWeapon,_unknown_30)==ML_PROJECTILE_FIRENODE_POSE_LIMIT,"projectile firing pose layout");


static int ml_mgl_prepare(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const uintptr_t row=ml_mgl_round?api->projectile_row(ml_mgl_round):0;
 HfProjectileSettings g;
 ml_mgl_problem="GL-28 grenade copy missing or invalid. Check projectile overrides.";
 if(!row || ml_mgl_round==HF_PROJECTILE_GL28_BELTFED_GRENADE_LAUNCHER ||
    api->read(row,&g,sizeof g) || g.type!=ml_mgl_round)return 0;
 ml_mgl_problem="G-7 Pineapple cluster copy or child count failed. Check explosion edits.";
 if(!ml_mgl_cap_cluster(mod))return 0;
 ml_mgl_problem="GL-28 grenade fuse or bounce settings failed verification.";
 /* Zero in an add_projectile descriptor inherits the donor's impact payload.
  * Clear it in the private live row instead. Keep the private cluster payload. */
 g.impact_explosion=0;
 g.expiry_explosion=ml_mgl_cluster;
 g.pellet_count=1;
 g.velocity=30.f;
 g.gravity=1.f;
 g.lifetime=2.f;
 g.lifetime_variance=0.f;
 g.arming_distance=0.f;
 g.ricochets=8;
 g.ricochet_angle=0.f;
 g.ricochet_min_speed=0.f;
 if(api->write(row,&g,sizeof g) || api->read(row,&g,sizeof g))return 0;
 api->log(mod,"EXOLAB MGL-33: round=%u impact=%u expiry=%u fuse=%.2f speed=%.1f ricochets=%u",
  g.type,g.impact_explosion,g.expiry_explosion,(double)g.lifetime,(double)g.velocity,g.ricochets);
 return g.type==ml_mgl_round && !g.impact_explosion && g.expiry_explosion==ml_mgl_cluster &&
        g.pellet_count==1 && g.lifetime==2.f && g.velocity==30.f && g.ricochets==8;
}

static int ml_mgl_configure(HfMod *mod,MlArsenalDef *arm,HfWeaponMagazine *mag){
 const HfApi *api=HF_API(mod);
 HfWeaponData *data=hf_record(mod,arm->entity,HfWeaponData);
 HfProjectileWeapon *gun=hf_record(mod,arm->entity,HfProjectileWeapon);
 /* Build 25480438. Mode 3 is burst even if another mod changes the Diligence. */
 const uint32_t mode=3u;
 if(!ml_mgl_ready)return ml_arm_refuse(arm,ml_mgl_problem?ml_mgl_problem:"GL-28 grenade failed fuse or bounce verification.");
 if(!data || data==hf_record(mod,arm->base,HfWeaponData))
  return ml_arm_refuse(arm,"Lumberer weapon settings missing or shared. Burst mode cannot be set safely.");
 if(!gun || gun==hf_record(mod,arm->base,HfProjectileWeapon))
  return ml_arm_refuse(arm,"Lumberer cannon firing record missing or shared.");
 /* The MGL has a single muzzle on the flamer rig. Use the same mounted
    cannon layout as the Piledriver and constrain the shot to that socket. */
 const uint32_t muzzle=(uint32_t)(api->resource_hash("muzzle")>>32);
 const uintptr_t limit=(uintptr_t)gun+ML_PROJECTILE_FIRENODE_POSE_LIMIT;
 float before,locked=0.f;
 if(muzzle!=ML_MGL_MUZZLE || api->read(limit,&before,sizeof before) ||
    !(before>=0.f && before<=180.f) || api->write(limit,&locked,sizeof locked))return ml_arm_refuse(arm,"MGL muzzle or firing angle could not be verified.");
 data->sway=0.f;
 data->recoil_drift_horizontal=data->recoil_drift_vertical=0.f;
 data->recoil_climb_horizontal=data->recoil_climb_vertical=0.f;
 data->recoil_multiplier_horizontal=data->recoil_multiplier_vertical=0.f;
 data->burst_rounds=3;
 for(unsigned i=0;i<3;i++){data->fire_modes[i]=mode;gun->fire_rate[i]=ML_MGL_RPM;}
 gun->projectile=gun->weapon_function_projectile_type=ml_mgl_round;
 gun->projectile_entity=0;
 gun->fire_node=muzzle;
 gun->shockwave_type=gun->use_faint_shockwave=0;
 ml_mgl_units[arm->position==ML_W_POSITION_RIGHT]=arm->entity;
 api->log(mod,"EXOLAB MGL-33: %s muzzle=%u pose limit=%.2f->0 RPM=%.0f",arm->id,muzzle,(double)before,(double)ML_MGL_RPM);
 gun->speed_multiplier=1.f;
 gun->infinite_ammo=0;
 gun->ejection_effect=gun->casing_effect=gun->link_effect=0;
 gun->casing_impact_type=gun->casing_audio_event=gun->casing_playbacks=0;
 mag->first_projectile=ml_mgl_round;
 for(unsigned i=0;i<sizeof mag->pattern/sizeof mag->pattern[0];i++)mag->pattern[i]=ml_mgl_round;
 mag->chambered=0;
 mag->starting_magazines=mag->max_magazines=mag->magazines_from_supply=0;
 arm->base_capacity=mag->capacity=45;
 return 1;
}
#endif
