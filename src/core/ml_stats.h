/* Mech Lab v0.8: read-only, source-backed frame + private arm statistics.
 * All raw game record reads happen after ENTITIES_READY on HellForge's game
 * thread; the UI reads immutable cached numbers. Never writes to vanilla data.
 * If a field is not supported by SDK17's accessible records, show N/A. */
#ifndef MECHLAB_STATS_H
#define MECHLAB_STATS_H
#include <stddef.h>
#include "ml_provenance.h"
void *memcpy(void*,const void*,size_t);
void *memset(void*,int,size_t);
#include "ml_passive_rules.h"
#define ML_STATS_ZONES ML_HEALTH_ZONE_COUNT
#define ML_SCOUT_ENTITY UINT64_C(0x9752BAB144B016C3)
typedef struct MlZoneStat {int id,health;uint32_t armor;uint32_t external;} MlZoneStat;
typedef struct MlChassisStat {
 int known,health,constitution,base_health,base_constitution;uint32_t armor,base_armor;
 float turning;uint32_t external;MlZoneStat zone[ML_STATS_ZONES];int zones;
} MlChassisStat;
/* Game-thread-captured Ballista Guidance Track settings; render uses a read-only snapshot. */
typedef struct MlGuidanceStat {
 uint32_t known, profile, sensor_bypass, global_bypass;
 float range_m, acquire_s, dead_zone_m;
} MlGuidanceStat;
typedef struct MlArmStat {
 uint32_t known,ammo,spare,magazines,armor,known_spread,known_windup,known_spinup,known_rate;
 int32_t health;
 float base_ammo,base_spare,base_rpm,base_spread_h,base_spread_v;
 float rpm,spinup,windup,spread_h,spread_v,heat_per_second,charge_seconds;
 uint32_t frame_heat,beam;
 int feed;
 float reload_seconds,status_strength,charge_damage_max;
 uint32_t preview_mask; /* Game-thread-confirmed private fields eligible for draft projections. */
 uint32_t projectile,damage,penetration,stagger,demolition,explosion;
 int32_t durable_damage;
 float blast_radius,projectile_speed;
 uint32_t known_damage,known_blast,pellets,status_type;
 int is_shield;
 uint64_t external; /* bits represent verified external differences, not Mech Lab modifiers */
} MlArmStat;
/* Field flags are recorded against the effective private records. An external
 * change becomes the new neutral baseline; only Mech Lab changes use green/red. */
/* The game-thread scanner publishes provider capabilities in the snapshot;
 * the UI never dereferences live cross-mod component pointers. */
#define MLPV_AMMO (1u<<0)
#define MLPV_RATE (1u<<1)
#define MLPV_SPREAD_H (1u<<2)
#define MLPV_SPREAD_V (1u<<3)
#define MLX_HEALTH (UINT64_C(1)<<0)
#define MLX_ARMOR (UINT64_C(1)<<1)
#define MLX_AMMO (UINT64_C(1)<<2)
#define MLX_SPARE (UINT64_C(1)<<3)
#define MLX_RATE (UINT64_C(1)<<4)
#define MLX_SPINUP (UINT64_C(1)<<5)
#define MLX_WINDUP (UINT64_C(1)<<6)
#define MLX_SPREAD_H (UINT64_C(1)<<7)
#define MLX_SPREAD_V (UINT64_C(1)<<8)
#define MLX_DAMAGE (UINT64_C(1)<<9)
#define MLX_DURABLE (UINT64_C(1)<<10)
#define MLX_PEN (UINT64_C(1)<<11)
#define MLX_STAGGER (UINT64_C(1)<<12)
#define MLX_DEMO (UINT64_C(1)<<13)
#define MLX_STATUS (UINT64_C(1)<<14)
#define MLX_BLAST (UINT64_C(1)<<15)
#define MLX_VELOCITY (UINT64_C(1)<<16)
#define MLX_TURNING (UINT64_C(1)<<17)
#define MLX_CONSTITUTION (UINT64_C(1)<<18)
#define MLX_ZONE_HP 1u
#define MLX_ZONE_ARMOR 2u
/* Publish snapshots on the game thread. Hold a reader lease throughout each
 * draw callback so a menu-open refresh never rewrites data the renderer reads. */
typedef struct MlStatCache {
 MlChassisStat frame;
 MlChassisStat assault;
 MlChassisStat soldier; /* separate source-backed Patriot clone */
 MlArmStat arms[MLA_COUNT];
 /* Provider IDs and numbers are published together in the same double buffer.
  * Never read the mutable game-thread registration table from the UI. */
 MlArmStat external_arms[MLA_EXTERNAL_MAX];
 MlGuidanceStat ballista_guidance[2];
 char external_ids[MLA_EXTERNAL_MAX][MLA_EXTERNAL_ID];
 uint32_t external_records;
 uint32_t external_count;
 uint32_t scan_number;
} MlStatCache;
static MlStatCache ml_stats_cache[2];
static uint32_t ml_stats_active,ml_stats_readers[2],ml_stats_ready;
static const MlStatCache *ml_stats_ui;
static int ml_stats_acquire(void){
 for(int retry=0;retry<8;retry++){
  uint32_t i=__atomic_load_n(&ml_stats_active,__ATOMIC_ACQUIRE)&1u;
  __atomic_fetch_add(&ml_stats_readers[i],1u,__ATOMIC_ACQ_REL);
  if(i==(__atomic_load_n(&ml_stats_active,__ATOMIC_ACQUIRE)&1u)){
   ml_stats_ui=&ml_stats_cache[i];return (int)i;
  }
  __atomic_fetch_sub(&ml_stats_readers[i],1u,__ATOMIC_ACQ_REL);
 }
 ml_stats_ui=0;return -1;
}
static void ml_stats_release(int i){
 ml_stats_ui=0;if(i>=0)__atomic_fetch_sub(&ml_stats_readers[i],1u,__ATOMIC_ACQ_REL);
}
static const MlStatCache *ml_stats_view(void){
 return ml_stats_ui?ml_stats_ui:&ml_stats_cache[__atomic_load_n(&ml_stats_active,__ATOMIC_ACQUIRE)&1u];
}
#define ml_scout_stats (ml_stats_view()->frame)
#define ml_assault_stats (ml_stats_view()->assault)
#define ml_soldier_stats (ml_stats_view()->soldier)
/* The following check never edits a stat. When get_live gives a verified
 * value that equals our private record, report a non-Mech-Lab base holder or
 * a Local Stats/live delta. If clone provenance is unavailable, checking the
 * donor is only valid when the clone actually inherited the donor value. */

static int ml_stats_owned_mod(const char*name,const char*owner){
 return name&&(ml_equal(name,"somethinglurks.mech-lab")||(owner&&ml_equal(name,owner)));
}
static int ml_stats_external(HfMod *mod,uint64_t entity,uint64_t donor,HfField field,
                            double actual,int intentional,const char*owner){
 if(intentional)return 0;
 double pre_edit=actual;
 int own_edit=ml_native_ledger(entity,field,&pre_edit,0);
 const HfApi*a=HF_API(mod);
 if(own_edit){
  HfLiveValue r={0};
  if(a->get_live && a->get_live(mod,entity,&field,&r) && r.now.type==field.type){
   /* Compare the PRE-Mech-Lab value to the provider's canonical base. */
   if(!mlp_approx(pre_edit,r.base.number))return 1;
  }
  return 0; /* Own edit alone is never yellow. Known anchors checked separately. */
 }
 if(!a->get_live)return 0;
 HfLiveValue v={0};
 if(a->get_live(mod,entity,&field,&v) && v.now.type==field.type){
  if(mlp_approx(v.now.number,actual) &&
     mlp_external(actual,v.now.number,v.base.number,
                       v.mod&&!ml_stats_owned_mod(v.mod,owner),intentional))return 1;
 }
 if(donor && donor!=entity){
  v=(HfLiveValue){0};
  if(a->get_live(mod,donor,&field,&v) && v.now.type==field.type){
   return mlp_external(actual,v.now.number,v.base.number,
                       v.mod&&!ml_stats_owned_mod(v.mod,owner),intentional);
  }
 }
 return 0;
}

/* SDK17's zone blocks are 0x228 bytes apart, zone_0 HP at 0x2F0.
 * This offset is mapped for build 25480438 and bounded by HfHealth size. */
static void ml_stats_zones(const HfHealth *health,MlZoneStat *out,int*count){
 *count=0;if(!health)return;
 const unsigned char *raw=(const unsigned char*)health;
 for(int z=0;z<ML_STATS_ZONES;z++){
  size_t a=(size_t)0x2E0+(size_t)z*0x228;
  size_t h=a+0x10;
  if(h+4>sizeof(HfHealth))break;
  uint32_t armor=0;int32_t hp=0;
  memcpy(&armor,raw+a,4);memcpy(&hp,raw+h,4);
  if(hp>0&&hp<2000000&&armor<100u){
   out[*count]=(MlZoneStat){z,(int)hp,armor,0};(*count)++;
  }
 }
}
/* For vanilla game data the dedicated row pointer may be unavailable,
 * but SDK17 get_live() can resolve a mapped table field read-only.
 * Verify returned types, ranges and success before exposing a number. */
static int ml_stats_live(HfMod*mod,uint32_t id,const HfField*field,float*out){
 const HfApi*a=HF_API(mod);HfLiveValue val={0};
 if(!id||!field||!out||!a->get_live)return 0;
 if(!a->get_live(mod,(HfRef)id,field,&val))return 0;
 double v=val.now.number;
 if(!(v>-1000000.0&&v<1000000.0))return 0;
 *out=(float)v;return 1;
}
/* Read the same source-backed weapon data for both built-in and provider arms.
 * Caller supplies the registered arm's owner mod for component access.
 * builtin_index=-1 means the provider's effective data is its neutral baseline.
 * Only run from HellForge's game thread; publish by the existing double buffer. */
static MlArmStat ml_stats_capture_arm(HfMod*mod,const MlArsenalDef*def,int builtin_index){
 const HfApi *a=HF_API(mod);
 MlArmStat s={0};
  s.is_shield=def->ammo_type==MLA_DEFENSIVE;
  if(!def->ready)return s;
  s.known=1;
  s.feed=ml_arm_runtime_feed(def);
  const HfHealth*wh=hf_record(mod,def->entity,HfHealth);
  if(wh){
   s.health=wh->health;s.armor=wh->armor_118;
   double original=0;
   if(ml_native_ledger(def->entity,(HfField)HF_FIELD(Health,health),&original,0))s.health=(int)original;
   if(ml_native_ledger(def->entity,(HfField)HF_FIELD(Health,armor_118),&original,0))s.armor=(uint32_t)original;
  }
  if(ml_heat_feed(def->ammo_type)){
   s.frame_heat=1;
   s.beam=def->ammo_type==MLA_HEAT_FEED;
   s.heat_per_second=s.beam?ML_GUILLOTINE_HEAT_PER_SEC:ML_GLADIUS_HEAT_PER_SEC;
   const HfWeaponHeat *heat=hf_record(mod,def->entity,HfWeaponHeat);
   if(heat && heat->firing_charge>0.f && heat->charge_gain_per_second>0.f)
    s.charge_seconds=heat->firing_charge/heat->charge_gain_per_second;
  }
  if(s.feed==MLA_TESLA_FEED || s.feed==MLA_RAIL_FEED || s.feed==MLA_CHEMICAL_FEED){
   const HfWeaponCharge *charge=hf_record(mod,def->entity,HfWeaponCharge);
   s.frame_heat=s.feed!=MLA_CHEMICAL_FEED;
   s.heat_per_second=s.feed==MLA_TESLA_FEED?ML_TESLA_CHARGE_HEAT_PER_SECOND:ML_RAIL_HEAT_PER_SECOND;
   if(charge){
    s.charge_seconds=charge->level_2;
    s.charge_damage_max=charge->damage_multiplier_overcharge;
   }
  }
  if(ml_single_round_reload(s.feed)){
   const HfWeaponReload *reload=hf_record(mod,def->entity,HfWeaponReload);
   if(reload)s.reload_seconds=reload->duration;
  }
  /* Probe optional records without logging normal absence. Only the checked
   * SDK accessor supplies data. Provider arms keep their existing path. */
  uint32_t stride=0;
  const int probe=builtin_index>=0 && a->component_record;
  const HfWeaponMagazine *m=hf_record(mod,def->entity,HfWeaponMagazine);
  const HfWeaponRounds *r=NULL;
  if(!probe || a->component_record("WeaponRoundsComponentData",def->entity,&stride))
   r=hf_record(mod,def->entity,HfWeaponRounds);
  const HfProjectileWeapon *pw=hf_record(mod,def->entity,HfProjectileWeapon);
  /* Projectile fallback can use a magazine even when the UI hides ammo. */
  if(!s.beam && s.feed!=MLA_TESLA_FEED && s.feed!=MLA_CHEMICAL_FEED && s.feed!=MLA_PILEDRIVER_FEED){
   if(pw && pw->projectile)s.projectile=pw->projectile;
   else if(r)s.projectile=r->primary_projectile;
   else if(m)s.projectile=m->first_projectile?m->first_projectile:m->pattern[0];
  }
  if((s.frame_heat && s.feed!=MLA_RAIL_FEED) || ml_spray_uses_fuel(s.feed)){m=NULL;r=NULL;}
  if(m){s.ammo=m->capacity;s.magazines=m->max_magazines;s.spare=m->starting_magazines;}
  else if(r){s.ammo=r->starting_rounds;s.spare=r->spare_rounds;}
  if(pw){
   s.known_rate=1;s.known_spinup=1;
   s.rpm=pw->fire_rate[1]>0?pw->fire_rate[1]:(pw->fire_rate[0]>0?pw->fire_rate[0]:pw->fire_rate[2]);
   s.spinup=pw->spinup_time;
  }
  const HfWeaponWindUp *wind=NULL;
  if(!probe || a->component_record("WeaponWindUpComponentData",def->entity,&stride))
   wind=hf_record(mod,def->entity,HfWeaponWindUp);
  if(wind){s.windup=wind->wind_up_seconds;s.known_windup=1;}
  const HfWeaponData *wd=hf_record(mod,def->entity,HfWeaponData);
  if(wd){s.spread_h=wd->horizontal_spread;s.spread_v=wd->vertical_spread;s.known_spread=1;}
  /* Read source-backed projectiles and damage only. SDK returns nothing
   * for a table row it cannot safely resolve on this game build. */
  uint32_t damage_id=0;
  if(s.feed==MLA_CHEMICAL_FEED)damage_id=ml_chemical_damage;
  if(s.feed==MLA_PILEDRIVER_FEED){
   damage_id=ml_piledriver_damage;
   s.explosion=ml_piledriver_impact;
  }
  if(s.feed==MLA_TESLA_FEED)damage_id=HF_DAMAGE_ARC3_ARC_THROWER;
  if(s.beam && a->beam_row){
   HfBeamSettings beam;
   const uintptr_t row=a->beam_row(ml_guillotine_beam);
   if(row && !a->read(row,&beam,sizeof beam) && beam.damage==ml_guillotine_damage)
    damage_id=beam.damage;
  }
  if(s.projectile){
   HfProjectileSettings ps={0};int got=0;
   if(a->projectile_row){
    uintptr_t ptr=a->projectile_row(s.projectile);
    if(ptr && a->read(ptr,&ps,sizeof ps)==0 && ps.type==s.projectile)got=1;
   }
   if(got){
    damage_id=ps.damage;s.explosion=ps.impact_explosion;
    s.projectile_speed=ps.velocity;s.pellets=ps.pellet_count;
   }else{
    float value=0;
    HfField projectile_damage=HF_FIELD(ProjectileSettings,damage);
    HfField projectile_blast=HF_FIELD(ProjectileSettings,impact_explosion);
    HfField projectile_velocity=HF_FIELD(ProjectileSettings,velocity);
    HfField projectile_pellets=HF_FIELD(ProjectileSettings,pellet_count);
    if(ml_stats_live(mod,s.projectile,&projectile_damage,&value))damage_id=(uint32_t)value;
    if(ml_stats_live(mod,s.projectile,&projectile_blast,&value))s.explosion=(uint32_t)value;
    if(ml_stats_live(mod,s.projectile,&projectile_velocity,&value))s.projectile_speed=value;
    if(ml_stats_live(mod,s.projectile,&projectile_pellets,&value))s.pellets=(uint32_t)value;
   }
  }
  if(damage_id){
   HfDamageInfo di={0};int got=0;
   if(a->damage_row){
    uintptr_t dp=a->damage_row(damage_id);
    if(dp&&a->read(dp,&di,sizeof di)==0&&di.id==damage_id)got=1;
   }
   if(got){
    s.known_damage=1;s.damage=(uint32_t)(di.standard_damage>0?di.standard_damage:0);
    s.durable_damage=di.durable_damage;s.penetration=di.armor_penetration[0];
    s.stagger=di.stagger;s.demolition=di.demolition;s.status_type=di.status_1_type;
    s.status_strength=di.status_1_strength;
   }else{
    float value=0;int n=0;
    HfField direct=HF_FIELD(DamageInfo,standard_damage);
    HfField durable=HF_FIELD(DamageInfo,durable_damage);
    HfField ap=HF_FIELD_AT(DamageInfo,armor_penetration,0);
    HfField stagger=HF_FIELD(DamageInfo,stagger);
    HfField demo=HF_FIELD(DamageInfo,demolition);
    HfField status=HF_FIELD(DamageInfo,status_1_type);
    HfField buildup=HF_FIELD(DamageInfo,status_1_strength);
    if(ml_stats_live(mod,damage_id,&direct,&value)){s.damage=(uint32_t)(value>0?value:0);n++;}
    if(ml_stats_live(mod,damage_id,&durable,&value)){s.durable_damage=(int32_t)value;n++;}
    if(ml_stats_live(mod,damage_id,&ap,&value)){s.penetration=(uint32_t)value;n++;}
    if(ml_stats_live(mod,damage_id,&stagger,&value)){s.stagger=(uint32_t)value;n++;}
    if(ml_stats_live(mod,damage_id,&demo,&value)){s.demolition=(uint32_t)value;n++;}
    if(ml_stats_live(mod,damage_id,&status,&value)){s.status_type=(uint32_t)value;n++;}
    if(ml_stats_live(mod,damage_id,&buildup,&value))s.status_strength=value;
    s.known_damage=n>=3;
   }
  }
  if(s.explosion){
   HfExplosionSettings ex={0};int got=0;
   if(a->explosion_row){
    uintptr_t xp=a->explosion_row(s.explosion);
    if(xp&&a->read(xp,&ex,sizeof ex)==0)got=1;
   }
   if(got){s.known_blast=1;s.blast_radius=ex.outer_radius;}
   else{
    float value=0;HfField radius=HF_FIELD(ExplosionSettings,outer_radius);
    if(ml_stats_live(mod,s.explosion,&radius,&value)){
     s.blast_radius=value;s.known_blast=1;
    }
   }
  }
  /* Preserve the effective value before any Mech Lab-owned equipment edit,
   * so the UI can color only an installed passive's improvement. */
  s.base_ammo=(float)s.ammo;s.base_spare=(float)s.spare;s.base_rpm=s.rpm;
  if(s.feed==MLA_HSG_FEED){s.spread_h=s.spread_v=279.25f;} /* Default 16 degree pattern, in mrad. */
  s.base_spread_h=s.spread_h;s.base_spread_v=s.spread_v;
  double under=0;
  double effective=0;
  if(ml_single_round_reload(s.feed) &&
     ml_native_ledger(def->entity,(HfField)HF_FIELD(WeaponMagazine,starting_magazines),&under,&effective)){
   s.base_spare=(float)under;s.spare=(uint32_t)effective;
  }
  if(m && ml_native_ledger(def->entity,(HfField)HF_FIELD(WeaponMagazine,capacity),&under,&effective)){
   s.base_ammo=(float)under;s.ammo=(uint32_t)effective;
  }
  if(r && ml_native_ledger(def->entity,(HfField)HF_FIELD(WeaponRounds,starting_rounds),&under,&effective)){
   s.base_ammo=(float)under;s.ammo=(uint32_t)effective;
  }
  if(r && ml_native_ledger(def->entity,(HfField)HF_FIELD(WeaponRounds,spare_rounds),&under,&effective)){
   s.base_spare=(float)under;s.spare=(uint32_t)effective;
  }
  if(pw){int rateidx=pw->fire_rate[1]>0?1:(pw->fire_rate[0]>0?0:2);
   HfField field=HF_FIELD_AT(ProjectileWeapon,fire_rate,1);field.offset=(uint16_t)(field.offset+(rateidx-1)*4);
   if(ml_native_ledger(def->entity,field,&under,&effective)){
    s.base_rpm=(float)under;s.rpm=(float)effective;
   }
  }
  if(wd){
   if(ml_native_ledger(def->entity,(HfField)HF_FIELD(WeaponData,horizontal_spread),&under,&effective)){
    s.base_spread_h=(float)under;s.spread_h=(float)effective;
   }
   if(ml_native_ledger(def->entity,(HfField)HF_FIELD(WeaponData,vertical_spread),&under,&effective)){
    s.base_spread_v=(float)under;s.spread_v=(float)effective;
   }
  }
  /* External detection applies only to values that are actually used by the
     private clone; the known Compatriot 2000-round override belongs to us. */
  if(builtin_index>=0){
  const uint64_t id=def->entity,donor=def->base;
  if(s.health>0 && ml_stats_external(mod,id,donor,(HfField)HF_FIELD(Health,health),s.health,0,0))s.external|=MLX_HEALTH;
  if(s.health>0 && ml_stats_external(mod,id,donor,(HfField)HF_FIELD(Health,armor_118),s.armor,0,0))s.external|=MLX_ARMOR;
  /* Verified unmodified Mech Lab ammunition baselines from the v0.7 arsenal.
   * Compare the pre-passive value; 2000 is intentional for Compatriot. */
  static const uint32_t known_ammo[MLA_COUNT]={14,1350,100,100,2000,2000,500,25,0,64,1350,14,25,500,64,0};
  if(builtin_index>=0 && !s.is_shield && !mlp_approx(s.base_ammo,known_ammo[builtin_index]))s.external|=MLX_AMMO;
  if(m){
   if(ml_stats_external(mod,id,donor,(HfField)HF_FIELD(WeaponMagazine,capacity),s.ammo,
          def->compatriot && mlp_approx(s.base_ammo,2000),0))s.external|=MLX_AMMO;
   if(ml_stats_external(mod,id,donor,(HfField)HF_FIELD(WeaponMagazine,starting_magazines),s.spare,0,0))s.external|=MLX_SPARE;
  }else if(r){
   if(ml_stats_external(mod,id,donor,(HfField)HF_FIELD(WeaponRounds,starting_rounds),s.ammo,0,0))s.external|=MLX_AMMO;
   if(ml_stats_external(mod,id,donor,(HfField)HF_FIELD(WeaponRounds,spare_rounds),s.spare,0,0))s.external|=MLX_SPARE;
  }
  if(pw){
   int idx=pw->fire_rate[1]>0?1:(pw->fire_rate[0]>0?0:2);
   HfField rate=HF_FIELD_AT(ProjectileWeapon,fire_rate,0);
   rate.offset=(uint16_t)(rate.offset+idx*sizeof(pw->fire_rate[0]));
   if(ml_stats_external(mod,id,donor,rate,s.rpm,0,0))s.external|=MLX_RATE;
   if(ml_stats_external(mod,id,donor,(HfField)HF_FIELD(ProjectileWeapon,spinup_time),s.spinup,0,0))s.external|=MLX_SPINUP;
  }
  if(wind && ml_stats_external(mod,id,donor,(HfField)HF_FIELD(WeaponWindUp,wind_up_seconds),s.windup,0,0))s.external|=MLX_WINDUP;
  if(wd){
   if(ml_stats_external(mod,id,donor,(HfField)HF_FIELD(WeaponData,horizontal_spread),s.spread_h,0,0))s.external|=MLX_SPREAD_H;
   if(ml_stats_external(mod,id,donor,(HfField)HF_FIELD(WeaponData,vertical_spread),s.spread_v,0,0))s.external|=MLX_SPREAD_V;
  }
  if(s.known_damage && damage_id){
   if(ml_stats_external(mod,damage_id,0,(HfField)HF_FIELD(DamageInfo,standard_damage),s.damage,0,0))s.external|=MLX_DAMAGE;
   if(ml_stats_external(mod,damage_id,0,(HfField)HF_FIELD(DamageInfo,durable_damage),s.durable_damage,0,0))s.external|=MLX_DURABLE;
   if(ml_stats_external(mod,damage_id,0,(HfField)HF_FIELD_AT(DamageInfo,armor_penetration,0),s.penetration,0,0))s.external|=MLX_PEN;
   if(ml_stats_external(mod,damage_id,0,(HfField)HF_FIELD(DamageInfo,stagger),s.stagger,0,0))s.external|=MLX_STAGGER;
   if(ml_stats_external(mod,damage_id,0,(HfField)HF_FIELD(DamageInfo,demolition),s.demolition,0,0))s.external|=MLX_DEMO;
   if(ml_stats_external(mod,damage_id,0,(HfField)HF_FIELD(DamageInfo,status_1_type),s.status_type,0,0))s.external|=MLX_STATUS;
  }
  if(s.known_blast && s.explosion &&
    ml_stats_external(mod,s.explosion,0,(HfField)HF_FIELD(ExplosionSettings,outer_radius),s.blast_radius,0,0))s.external|=MLX_BLAST;
  if(s.projectile && s.projectile_speed>0 &&
    ml_stats_external(mod,s.projectile,0,(HfField)HF_FIELD(ProjectileSettings,velocity),s.projectile_speed,0,0))s.external|=MLX_VELOCITY;
  } /* End of EXOLab-owned provenance checks. */
  return s;
}
#define ML_BALLISTA_LEFT "somethinglurks.weapon.spearhead-loft-left"
#define ML_BALLISTA_RIGHT "somethinglurks.weapon.ballista-right"
static const MlGuidanceStat*ml_guidance_view(const char *id){
 const MlStatCache *v=ml_stats_view();
 if(ml_equal(id,ML_BALLISTA_LEFT))return &v->ballista_guidance[0];
 if(ml_equal(id,ML_BALLISTA_RIGHT))return &v->ballista_guidance[1];
 return 0;
}
/* The getters live in mechlab.dll on the unified build. Resolve at runtime
 * only on Windows/game thread so isolated EXOLab tests do not require Ballista. */
static void ml_guidance_capture(MlStatCache *c){
 if(!c)return;
#if defined(_WIN32)
 void *self=GetModuleHandleA("mechlab.dll");
 if(!self)return;
 typedef int (*GetTuning)(const char*,float*,float*);
 typedef int (*GetZone)(const char*,float*);
 typedef int (*GetProfile)(const char*,uint32_t*);
 typedef int (*GetBypass)(const char*,int*);
 typedef int (*GetGlobal)(int*);
 GetTuning tuning=(GetTuning)GetProcAddress(self,"spearhead_get_weapon_targeting");
 GetZone zone=(GetZone)GetProcAddress(self,"spearhead_get_weapon_dead_zone");
 GetProfile profile=(GetProfile)GetProcAddress(self,"spearhead_get_weapon_target_profile");
 GetBypass bypass=(GetBypass)GetProcAddress(self,"spearhead_get_weapon_los_bypass");
 GetGlobal global=(GetGlobal)GetProcAddress(self,"spearhead_get_sensor_override");
 if(!tuning||!zone||!profile||!bypass||!global)return;
 int global_enabled=0;global(&global_enabled);
 for(int i=0;i<2;i++){
  const char *id=i==0?ML_BALLISTA_LEFT:ML_BALLISTA_RIGHT;
  MlGuidanceStat *s=&c->ballista_guidance[i];int occlusion=0;
  if(tuning(id,&s->range_m,&s->acquire_s)&&
     zone(id,&s->dead_zone_m)&&profile(id,&s->profile)&&
     bypass(id,&occlusion)&&
     s->range_m>=20.f&&s->range_m<=800.f&&s->acquire_s>=.05f&&s->acquire_s<=10.f){
    s->sensor_bypass=(uint32_t)!!occlusion;
    s->global_bypass=(uint32_t)!!global_enabled;s->known=1;
  }
 }
#endif
}
static int ml_stats_capture(HfMod*mod){
 const HfApi *a=HF_API(mod);
 uint32_t next=(__atomic_load_n(&ml_stats_active,__ATOMIC_ACQUIRE)&1u)^1u;
 if(__atomic_load_n(&ml_stats_readers[next],__ATOMIC_ACQUIRE))return 0;
 MlStatCache *snapshot=&ml_stats_cache[next];
 /* No renderer may hold a lease for the inactive destination. */
 memset(snapshot,0,sizeof *snapshot);

 MlChassisStat f={0};
 const HfHealth *h=hf_record(mod,ML_SCOUT_ENTITY,HfHealth);
 const HfRotation *rot=hf_record(mod,ML_SCOUT_ENTITY,HfRotation);
 if(h&&h->health>0){
  f.known=1;f.health=h->health;f.constitution=h->constitution;f.armor=h->armor_118;
  f.turning=rot?rot->rotation_turn_speed:0.f;
 {double base=0;if(ml_native_ledger(ML_SCOUT_ENTITY,(HfField)HF_FIELD(Rotation,rotation_turn_speed),&base,0))f.turning=(float)base;}
  f.base_health=f.health;f.base_constitution=f.constitution;f.base_armor=f.armor;
  double underlying=0;
  if(ml_native_ledger(ML_SCOUT_ENTITY,(HfField)HF_FIELD(Health,health),&underlying,0))f.base_health=(int)underlying;
  if(ml_native_ledger(ML_SCOUT_ENTITY,(HfField)HF_FIELD(Health,constitution),&underlying,0))f.base_constitution=(int)underlying;
  if(ml_native_ledger(ML_SCOUT_ENTITY,(HfField)HF_FIELD(Health,armor_118),&underlying,0))f.base_armor=(uint32_t)underlying;
  ml_stats_zones(h,f.zone,&f.zones);
  for(int i=0;i<f.zones;i++){
   HfField hp=HF_FIELD(Health,zone_4_health);
   hp.offset=(uint16_t)(hp.offset+(f.zone[i].id-4)*0x228);
   double original=0;
   if(ml_native_ledger(ML_SCOUT_ENTITY,hp,&original,0))f.zone[i].health=(int)original;
   HfField armor=HF_FIELD(Health,zone_4_armor);
   armor.offset=(uint16_t)(armor.offset+(f.zone[i].id-4)*ML_HEALTH_ZONE_STRIDE);
   if(ml_native_ledger(ML_SCOUT_ENTITY,armor,&original,0))f.zone[i].armor=(uint32_t)original;
  }
 }else a->log(mod,"EXOLAB STATS FRAME: Scout private chassis not readable; frame stats will indicate unavailable");
 if(f.known){
  HfField hp=HF_FIELD(Health,health),con=HF_FIELD(Health,constitution),arm=HF_FIELD(Health,armor_118);
  HfField turn=HF_FIELD(Rotation,rotation_turn_speed);
  /* The Scout's known mod-authored *unmodified* baseline is 1200/1200/3,
   * 105 degrees/s. A local editor's health=2000 is thus identifiable even
   * if the loader cannot report a private clone's get_live provenance. */
  /* For fields with trusted Scout reference values, do NOT mix in a
   * potentially different donor or mod holder: the Scout itself intentionally
   * changes vanilla's base during entity registration. */
  if(f.base_health!=1200)f.external|=(uint32_t)MLX_HEALTH;
  if(f.base_constitution!=1200)f.external|=(uint32_t)MLX_CONSTITUTION;
  if(f.base_armor!=3)f.external|=(uint32_t)MLX_ARMOR;
  if(rot && !mlp_approx(f.turning,105.0))f.external|=(uint32_t)MLX_TURNING;
  (void)hp;(void)con;(void)arm;(void)turn;
  /* Zone record offsets have been verified against SDK17's Health layout. */
  for(int z=0;z<f.zones;z++){
   HfField zhp=HF_FIELD(Health,zone_4_health),za=HF_FIELD(Health,zone_4_armor);
   zhp.offset=(uint16_t)((int)zhp.offset+(f.zone[z].id-4)*0x228);
   za.offset=(uint16_t)((int)za.offset+(f.zone[z].id-4)*0x228);
   static const int base_hp[8]={400,400,400,400,385,385,10,10};
   static const uint32_t base_armor[8]={4,4,4,4,2,2,0,0};
   int id=f.zone[z].id;
   if(id>=0&&id<8){
    if(f.zone[z].health!=base_hp[id])f.zone[z].external|=MLX_ZONE_HP;
    if(f.zone[z].armor!=base_armor[id])f.zone[z].external|=MLX_ZONE_ARMOR;
   }else{
    if(ml_stats_external(mod,ML_SCOUT_ENTITY,0,zhp,f.zone[z].health,0,"somethinglurks.scout-frame"))f.zone[z].external|=MLX_ZONE_HP;
    if(ml_stats_external(mod,ML_SCOUT_ENTITY,0,za,f.zone[z].armor,0,"somethinglurks.scout-frame"))f.zone[z].external|=MLX_ZONE_ARMOR;
   }
  }
 }
 snapshot->frame=f;
 /* The Soldier is cloned directly from the stock Patriot, without any
  * balance changes. Its actual live/private data is authoritative. */
 MlChassisStat soldier={0};
 uint64_t sid=ml_soldier_chassis();
 if(sid && sid!=HF_ENTITY_EXO45_PATRIOT_EXOSUIT){
  const HfHealth*hs=hf_record(mod,sid,HfHealth);
  const HfRotation*rs=hf_record(mod,sid,HfRotation);
  if(hs && hs->health>0){
   soldier.known=1;soldier.health=hs->health;
   soldier.constitution=hs->constitution;soldier.armor=hs->armor_118;
   soldier.turning=rs?rs->rotation_turn_speed:0.f;
 {double base=0;if(ml_native_ledger(sid,(HfField)HF_FIELD(Rotation,rotation_turn_speed),&base,0))soldier.turning=(float)base;}
   soldier.base_health=soldier.health;
   soldier.base_constitution=soldier.constitution;
   soldier.base_armor=soldier.armor;
   double original=0;
   if(ml_native_ledger(sid,(HfField)HF_FIELD(Health,health),&original,0))soldier.base_health=(int)original;
   if(ml_native_ledger(sid,(HfField)HF_FIELD(Health,constitution),&original,0))soldier.base_constitution=(int)original;
   if(ml_native_ledger(sid,(HfField)HF_FIELD(Health,armor_118),&original,0))soldier.base_armor=(uint32_t)original;
   ml_stats_zones(hs,soldier.zone,&soldier.zones);
  for(int i=0;i<soldier.zones;i++){
   HfField hp=HF_FIELD(Health,zone_4_health);
   hp.offset=(uint16_t)(hp.offset+(soldier.zone[i].id-4)*0x228);
   double original=0;
   if(ml_native_ledger(sid,hp,&original,0))soldier.zone[i].health=(int)original;
   HfField armor=HF_FIELD(Health,zone_4_armor);
   armor.offset=(uint16_t)(armor.offset+(soldier.zone[i].id-4)*ML_HEALTH_ZONE_STRIDE);
   if(ml_native_ledger(sid,armor,&original,0))soldier.zone[i].armor=(uint32_t)original;
  }
   if(ml_stats_external(mod,sid,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,(HfField)HF_FIELD(Health,health),soldier.base_health,0,0))soldier.external|=MLX_HEALTH;
   if(ml_stats_external(mod,sid,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,(HfField)HF_FIELD(Health,constitution),soldier.base_constitution,0,0))soldier.external|=MLX_CONSTITUTION;
   if(ml_stats_external(mod,sid,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,(HfField)HF_FIELD(Health,armor_118),soldier.base_armor,0,0))soldier.external|=MLX_ARMOR;
   if(rs&&ml_stats_external(mod,sid,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,(HfField)HF_FIELD(Rotation,rotation_turn_speed),soldier.turning,0,0))soldier.external|=MLX_TURNING;
  }
 }
 snapshot->soldier=soldier;
 MlChassisStat assault={0};
 uint64_t aid=ml_assault_chassis();
 const HfHealth *ah=aid?hf_record(mod,aid,HfHealth):0;
 const HfRotation *ar=aid?hf_record(mod,aid,HfRotation):0;
 if(ah){
  assault.known=1;
  assault.health=assault.base_health=ah->health;
  assault.constitution=assault.base_constitution=ah->constitution;
  assault.armor=assault.base_armor=ah->armor_118;
  assault.turning=ar?ar->rotation_turn_speed:0.f;
 {double base=0;if(ml_native_ledger(aid,(HfField)HF_FIELD(Rotation,rotation_turn_speed),&base,0))assault.turning=(float)base;}
  double original=0;
  if(ml_native_ledger(aid,(HfField)HF_FIELD(Health,health),&original,0))assault.base_health=(int)original;
  if(ml_native_ledger(aid,(HfField)HF_FIELD(Health,constitution),&original,0))assault.base_constitution=(int)original;
  if(ml_native_ledger(aid,(HfField)HF_FIELD(Health,armor_118),&original,0))assault.base_armor=(uint32_t)original;
  ml_stats_zones(ah,assault.zone,&assault.zones);
  for(int i=0;i<assault.zones;i++){
   HfField hp=HF_FIELD(Health,zone_4_health);
   hp.offset=(uint16_t)(hp.offset+(assault.zone[i].id-4)*0x228);
   double original=0;
   if(ml_native_ledger(aid,hp,&original,0))assault.zone[i].health=(int)original;
   HfField armor=HF_FIELD(Health,zone_4_armor);
   armor.offset=(uint16_t)(armor.offset+(assault.zone[i].id-4)*ML_HEALTH_ZONE_STRIDE);
   if(ml_native_ledger(aid,armor,&original,0))assault.zone[i].armor=(uint32_t)original;
  }
 }
 snapshot->assault=assault;
 for(int i=0;i<MLA_COUNT;i++){
  snapshot->arms[i]=ml_stats_capture_arm(mod,&ml_arsenal[i],i);
 }
 /* Provider records are only eligible after registration and must remain
  * independently private. A failed revalidation leaves no cached stats. */
 for(int i=0;i<ml_external_count&&i<MLA_EXTERNAL_MAX;i++){
  const struct MlExternalWeapon *e=&ml_external[i];
  uint32_t capacity=0;
  if(!e->ready||!e->owner||!e->entity||
     !ml_external_verify(e->owner,e->entity,e->donor,e->kind,&capacity))continue;
  MlArsenalDef ext={0};
  ext.id=e->id;ext.entity=e->entity;ext.base=e->donor;ext.ready=1;
  ext.ammo_type=e->kind==ML_W_FEED_DEFENSIVE?MLA_DEFENSIVE:
                (e->kind==ML_W_FEED_ROUNDS?MLA_ROUNDS_FEED:MLA_MAGAZINE);
  ext.base_capacity=capacity;
  snapshot->external_arms[i]=ml_stats_capture_arm(e->owner,&ext,-1);
  /* Publishing eligibility, rather than raw pointers, keeps render callbacks
   * away from provider-owned ECS records. Provider records are never edited
   * by the preview; the game thread still decides whether a saved edit works. */
  if(snapshot->external_arms[i].known && a->set_live){
   MlArmStat *stat=&snapshot->external_arms[i];
   const char*feed=e->kind==ML_W_FEED_ROUNDS?
     "WeaponRoundsComponentData":"WeaponMagazineComponentData";
   if(e->kind!=ML_W_FEED_DEFENSIVE &&
      ml_external_private_component(e,feed))stat->preview_mask|=MLPV_AMMO;
   if(ml_external_ballistic(e) && stat->known_rate)
     stat->preview_mask|=MLPV_RATE;
   if(ml_external_private_component(e,"WeaponDataComponentData") && stat->known_spread){
    if(stat->base_spread_h>0.f)stat->preview_mask|=MLPV_SPREAD_H;
    if(stat->base_spread_v>0.f)stat->preview_mask|=MLPV_SPREAD_V;
   }
  }
  if(snapshot->external_arms[i].known){
   ml_external_copy(snapshot->external_ids[i],e->id);
   snapshot->external_records++;
  }
 }

 for(int i=0;i<MLA_COUNT;i++){
  uint64_t v=snapshot->arms[i].external;
  while(v){snapshot->external_count+=(uint32_t)(v&1u);v>>=1;}
 }
 uint32_t fv=snapshot->frame.external|snapshot->soldier.external;
 while(fv){snapshot->external_count+=fv&1u;fv>>=1;}
 for(int z=0;z<snapshot->frame.zones;z++){
  if(snapshot->frame.zone[z].external&MLX_ZONE_HP)snapshot->external_count++;
  if(snapshot->frame.zone[z].external&MLX_ZONE_ARMOR)snapshot->external_count++;
 }
 ml_guidance_capture(snapshot);
 snapshot->scan_number=ml_stats_cache[__atomic_load_n(&ml_stats_active,__ATOMIC_ACQUIRE)&1u].scan_number+1u;
 __atomic_store_n(&ml_stats_active,next,__ATOMIC_RELEASE);
 __atomic_store_n(&ml_stats_ready,1u,__ATOMIC_RELEASE);
 if(snapshot->scan_number==1)a->log(mod,"EXOLAB STATS: scanned %d private arms + %u provider arms, external markers=%u scan=%u (read only)",MLA_COUNT,
        (unsigned)snapshot->external_records,(unsigned)snapshot->external_count,(unsigned)snapshot->scan_number);
 return 1;
}
static const MlArmStat*ml_stats_arm(const char*id){
 if(!id)return 0;
 const MlStatCache *view=ml_stats_view();
 for(int i=0;i<MLA_COUNT;i++)if(ml_equal(ml_arsenal[i].id,id))return &view->arms[i];
 for(int i=0;i<MLA_EXTERNAL_MAX;i++)
  if(view->external_ids[i][0]&&ml_equal(view->external_ids[i],id))return &view->external_arms[i];
 return 0;
}
static int ml_stats_is_external(const char*id){
 if(!id)return 0;
 const MlStatCache *view=ml_stats_view();
 for(int i=0;i<MLA_EXTERNAL_MAX;i++)
  if(view->external_ids[i][0]&&ml_equal(view->external_ids[i],id))return 1;
 return 0;
}
#endif
