#ifndef ML_NATIVE_PASSIVES_H
#define ML_NATIVE_PASSIVES_H
/* Only EXOLab private chassis/arms, or registered and independently private
 * provider arm records may be edited. Shared donor records are never written.
 * No projectile/damage table writes.
 * All writes are performed on the HellForge game thread, aboard ship.
 * The owned-edit ledger allows clean rollback on a profile change. */
#include "ml_passive_rules.h"
#include "ml_utility_ids.h"
#include "ml_reactor_rules.h"
void *memcpy(void*,const void*,size_t);
#define ML_NATIVE_WRITES 512
#ifndef ML_SCOUT_ENTITY
#define ML_SCOUT_ENTITY UINT64_C(0x9752BAB144B016C3)
#endif

/* Soldier owns its private Patriot clone and publishes its id. Resolve only
 * when the Soldier mod is loaded; never guess hashes or edit vanilla. */
typedef uint64_t (*MlSoldierChassisFn)(void);
static uint64_t ml_soldier_chassis(void){
 void *module=GetModuleHandleA("mechlab.dll");
 if(!module)return 0;
 MlSoldierChassisFn get=(MlSoldierChassisFn)GetProcAddress(module,"soldier_mechlab_chassis");
 return get?get():0;
}
static HfRef ml_assault_chassis(void){
 void *module=GetModuleHandleA("mechlab.dll");
 if(!module)return 0;
 MlSoldierChassisFn get=(MlSoldierChassisFn)GetProcAddress(module,"exolab_assault_chassis");
 return get?get():0;
}

typedef struct MlOwnedEdit {uint64_t entity; HfField field;double original,effective;int active;} MlOwnedEdit;
static MlOwnedEdit g_native_edit[ML_NATIVE_WRITES];
static uint64_t g_native_profile_hash;
static int g_native_profile_set;
static uint32_t g_native_refresh;
static uint32_t g_native_external_seen;

static int ml_field_match(HfField a,HfField b){
 return a.offset==b.offset && a.type==b.type && ml_equal(a.component,b.component);
}
static int ml_native_ledger(uint64_t entity,HfField field,double *original,double *effective){
 for(int i=0;i<ML_NATIVE_WRITES;i++)if(g_native_edit[i].active&&g_native_edit[i].entity==entity&&ml_field_match(g_native_edit[i].field,field)){
  if(original)*original=g_native_edit[i].original;
  if(effective)*effective=g_native_edit[i].effective;
  return 1;
 }
 return 0;
}
static uint64_t ml_native_hash_text(uint64_t h,const char*s){
 if(!s)return h;
 for(;*s;s++){h^=(uint8_t)*s;h*=UINT64_C(1099511628211);}return h;
}
static const MlProfile *ml_native_profile(void){
#ifdef ML_NATIVE_RUNTIME_PROFILE
 return ML_NATIVE_RUNTIME_PROFILE();
#else
 return g_active_profile>=0 && g_active_profile<g_profile_count?&g_profiles[g_active_profile]:NULL;
#endif
}
static uint64_t ml_native_profile_signature(void){
 uint64_t h=UINT64_C(14695981039346656037);
 const MlProfile *p=ml_native_profile();
 if(!p)return h;
 h=ml_native_hash_text(h,p->frame_id);
 for(int i=0;i<ML_SLOTS;i++)h=ml_native_hash_text(h,p->item_ids[i]);
 return h;
}
static int ml_native_restore(HfMod*mod){
 int failed=0;
 const HfApi*a=HF_API(mod);
 for(int i=0;i<ML_NATIVE_WRITES;i++){
  MlOwnedEdit*e=&g_native_edit[i];if(!e->active)continue;
  /* NULL restores the value that existed before THIS mod's live edit. */
  int result=a->set_live? a->set_live(mod,e->entity,&e->field,0,0):0;
  if(!result){
   a->log(mod,"EXOLAB PASSIVE RESTORE FAILED: entity=%016llx component=%s offset=%u",
    (unsigned long long)e->entity,e->field.component,(unsigned)e->field.offset);
   failed++;continue; /* Keep ownership so the next ship tick can retry. */
  }
  *e=(MlOwnedEdit){0};
 }
 return !failed;
}
/* External ownership is expressly opted into through register_external(),
 * but that does not imply every component on the clone is independently
 * writable. Compare each specific record with the donor before set_live.
 * The provider handle is used only to READ its components; EXOLab holds its
 * own live-edit ledger and uses its own mod handle for edits and rollback. */
static const struct MlExternalWeapon*ml_native_provider(uint64_t entity){
 for(int i=0;i<ml_external_count;i++){
  const struct MlExternalWeapon*e=&ml_external[i];
  if(e->ready&&e->owner&&e->entity==entity)return e;
 }
 return 0;
}
static int ml_native_get_number(HfMod*mod,uint64_t entity,HfField f,double *v){
 if(!entity||!v)return 0;
 const struct MlExternalWeapon*provider=ml_native_provider(entity);
 if(provider && !ml_external_private_component(provider,f.component))return 0;
 const HfApi*a=HF_API(mod);
 HfLiveValue read={0};
 if(a->get_live && a->get_live(mod,entity,&f,&read)&&read.now.type==f.type &&
    read.now.number>=0.0 && read.now.number<1000000.){
  *v=read.now.number;return 1;
 }
 /* Fallback to an SDK-verified private component record. Restrict both the
  * target identity and component type; never follow untrusted pointers. */
 int allowed=entity==ML_SCOUT_ENTITY || (entity!=0 && (entity==ml_soldier_chassis()||entity==ml_assault_chassis()));
 if(!allowed)for(int i=0;i<MLA_COUNT;i++)if(ml_arsenal[i].ready&&ml_arsenal[i].entity==entity){allowed=1;break;}
 if(provider || (entity && (entity==g_turret_private_entity || entity==g_aux_turret_private_entity)))allowed=1;
 if(!allowed || f.size!=4)return 0;
 HfMod*reader=provider?provider->owner:mod;
 const unsigned char*bytes=0;size_t length=0;
 if(ml_equal(f.component,"HealthComponentData")){
  bytes=(const unsigned char*)hf_record(reader,entity,HfHealth);length=sizeof(HfHealth);
 }else if(ml_equal(f.component,"RotationComponentData")){
  bytes=(const unsigned char*)hf_record(reader,entity,HfRotation);length=sizeof(HfRotation);
 }else if(ml_equal(f.component,"WeaponMagazineComponentData")){
  bytes=(const unsigned char*)hf_record(reader,entity,HfWeaponMagazine);length=sizeof(HfWeaponMagazine);
 }else if(ml_equal(f.component,"WeaponRoundsComponentData")){
  bytes=(const unsigned char*)hf_record(reader,entity,HfWeaponRounds);length=sizeof(HfWeaponRounds);
 }else if(ml_equal(f.component,"ProjectileWeaponComponentData")){
  bytes=(const unsigned char*)hf_record(reader,entity,HfProjectileWeapon);length=sizeof(HfProjectileWeapon);
 }else if(ml_equal(f.component,"WeaponDataComponentData")){
  bytes=(const unsigned char*)hf_record(reader,entity,HfWeaponData);length=sizeof(HfWeaponData);
 }
 if(!bytes || (size_t)f.offset+4u>length)return 0;
 if(f.type==HF_TYPE_F32){float n=0;memcpy(&n,bytes+f.offset,4);
  if(!(n>=0.f&&n<1000000.f))return 0;*v=n;return 1;
 }
 if(f.type==HF_TYPE_I32){int32_t n=0;memcpy(&n,bytes+f.offset,4);
  if(n<0 || n>=1000000)return 0;*v=n;return 1;
 }
 if(f.type==HF_TYPE_U32){uint32_t n=0;memcpy(&n,bytes+f.offset,4);
  if(n>=1000000u)return 0;*v=n;return 1;
 }
 return 0;
}
static int ml_native_write(HfMod*mod,uint64_t entity,HfField field,double value){
 const HfApi*a=HF_API(mod);if(!entity||!a->set_live)return 0;
 const struct MlExternalWeapon*provider=ml_native_provider(entity);
 if(provider && !ml_external_private_component(provider,field.component))return 0;
 double before=0;
 if(!ml_native_get_number(mod,entity,field,&before))return 0;
 if(mlp_approx(before,value))return 1;
 HfValue v={0};v.type=field.type;v.number=value;
 int status=a->set_live(mod,entity,&field,&v,0);
 if(!status)return 0;
 for(int i=0;i<ML_NATIVE_WRITES;i++)if(g_native_edit[i].active && g_native_edit[i].entity==entity && ml_field_match(g_native_edit[i].field,field)){
  g_native_edit[i].effective=value;return 1;
 }
 for(int i=0;i<ML_NATIVE_WRITES;i++)if(!g_native_edit[i].active){
  g_native_edit[i]=(MlOwnedEdit){entity,field,before,value,1};
  return 1;
 }
 /* No room to track the write: immediately undo it. */
 a->set_live(mod,entity,&field,0,0);return 0;
}
static int ml_native_scaled(HfMod*mod,uint64_t entity,HfField field,float factor,int integer,uint32_t cap){
 double val=0;if(!ml_native_get_number(mod,entity,field,&val))return 0;
 double out=val*(double)factor;
 if(integer)out=(double)(uint32_t)(out+0.5);
 if(out>cap)out=(double)cap;
 return ml_native_write(mod,entity,field,out);
}
static float ml_profile_reserve_mul(const MlProfile *p,float ammo){
 if(p)for(int i=0;i<g_frame_count;i++)if(ml_equal(g_frames[i].id,p->frame_id)){
  for(int j=0;j<g_frames[i].slots;j++)
   if(ml_equal(g_frames[i].slot[j].id,"utility.2") && ml_equal(p->item_ids[j],ML_U_PACKHORSE))
    return 1.5f*ammo;
  break;
 }
 return ammo;
}
static MlPassiveRule ml_native_profile_passives(const MlProfile*p){
 MlPassiveRule rule=ml_passive_rule("");
 if(!p)return rule;
 for(int i=0;i<g_frame_count;i++)if(ml_equal(g_frames[i].id,p->frame_id)){
  for(int j=0;j<g_frames[i].slots;j++)if(ml_equal(g_frames[i].slot[j].id,"utility.2")){
   if(ml_equal(p->item_ids[j],ML_U_BULWARK)){
    rule.health_mul*=1.5f;rule.arm_mul*=1.5f;rule.zone_health_mul*=1.5f;
    rule.armor_add++;rule.distributed_armor_add++;
   }
  }
  for(int j=0;j<g_frames[i].slots;j++){
   if(!ml_equal(g_frames[i].slot[j].kind,"passive"))continue;
   int duplicate=0;
   for(int prev=0;prev<j;prev++)
    if(ml_equal(g_frames[i].slot[prev].kind,"passive") && ml_equal(p->item_ids[prev],p->item_ids[j]))
     duplicate=1;
   if(!duplicate)rule=ml_passive_merge(rule,ml_passive_rule(p->item_ids[j]));
  }
  break;
 }
#ifdef ML_TUNING
 tune_profile(&rule,p,0,0,0);
#endif
 return rule;
}
static int ml_native_ballistic(const MlArsenalDef*d){
 /* Ballistic guns, not rocket propellants, spray nozzles, or defensive arms. */
 return d->ammo_type!=MLA_DEFENSIVE && !ml_heat_feed(d->ammo_type) && !ml_is_plasma_repeater(d) &&
        d->base!=MLA_ROCKET&&d->base!=MLA_LUMBERER_FLAMER_L;
}
static MlReactorRule ml_profile_reactor(const MlProfile *profile){
 for(int i=0;i<g_frame_count;i++)if(ml_equal(g_frames[i].id,profile->frame_id)){
  for(int j=0;j<g_frames[i].slots;j++)
   if(ml_equal(g_frames[i].slot[j].id,"reactor.1"))return ml_reactor_rule(profile->item_ids[j]);
  break;
 }
 return ml_reactor_rule(0);
}
/* Main health and each populated zone have independent armor and overflow. */
static void ml_native_integrity(HfMod *mod,HfRef id,HfField armor,HfField hp,HfField constitution,
                                  uint32_t base_armor,int bonus,float health_factor,int *ok,int *fail){
 MlArmorBalance adjusted=ml_armor_balance(base_armor,bonus,health_factor);
 if(adjusted.armor!=base_armor){
  if(ml_native_write(mod,id,armor,adjusted.armor))(*ok)++;else (*fail)++;
 }
 if(adjusted.integrity!=1.f){
  if(ml_native_scaled(mod,id,hp,adjusted.integrity,1,1000000u))(*ok)++;else (*fail)++;
  if(ml_native_scaled(mod,id,constitution,adjusted.integrity,1,1000000u))(*ok)++;else (*fail)++;
 }
}
static void ml_native_main_integrity(HfMod *mod,HfRef id,const HfHealth *health,
                                    int bonus,float factor,int *ok,int *fail){
 if(!health || health->health<=0 || health->armor_118>=100)return;
 ml_native_integrity(mod,id,(HfField)HF_FIELD(Health,armor_118),(HfField)HF_FIELD(Health,health),
    (HfField)HF_FIELD(Health,constitution),health->armor_118,bonus,factor,ok,fail);
}
static void ml_native_health_zones(HfMod *mod,HfRef id,const HfHealth *health,
                                   float module,MlPassiveRule rule,int *ok,int *fail){
 if(!health)return;
 for(int zone=0;zone<ML_HEALTH_ZONE_COUNT;zone++){
  int delta=(zone-4)*ML_HEALTH_ZONE_STRIDE;
  HfField hp=HF_FIELD(Health,zone_4_health);
  HfField armor=HF_FIELD(Health,zone_4_armor);
  HfField constitution=HF_FIELD(Health,zone_4_constitution);
  hp.offset=(uint16_t)(hp.offset+delta);
  armor.offset=(uint16_t)(armor.offset+delta);
  constitution.offset=(uint16_t)(constitution.offset+delta);
  if((size_t)constitution.offset+sizeof(int32_t)>sizeof(*health))break;
  int32_t base=0;
  uint32_t armor_class=0;
  memcpy(&base,(const char*)health+hp.offset,sizeof base);
  memcpy(&armor_class,(const char*)health+armor.offset,sizeof armor_class);
  if(base<=0 || base>=1000000 || armor_class>=100)continue;
  float factor=rule.zone_health_mul*(zone<8?module:1.f)*(zone<3?rule.cockpit_mul:1.f);
  ml_native_integrity(mod,id,armor,hp,constitution,armor_class,rule.distributed_armor_add,factor,ok,fail);
  if(zone<8 && rule.spall_mul!=1.f){
   HfField transfer=HF_FIELD(Health,zone_4_affects_main_health);
   transfer.offset=(uint16_t)(transfer.offset+delta);
   if(ml_native_scaled(mod,id,transfer,rule.spall_mul,0,1000000u))(*ok)++;else (*fail)++;
  }
 }
}
/* Select the mounted M-103 from the active saved profile. */
static int ml_turret_selected(int side){
 const MlProfile *p=ml_native_profile();
 if(!p)return 0;
 if(!ml_is_builtin_frame(p->frame_id))return 0;
 for(int f=0;f<g_frame_count;f++)if(ml_equal(g_frames[f].id,p->frame_id)){
  for(int i=0;i<g_frames[f].slots;i++)
   if(ml_equal(g_frames[f].slot[i].id,side?"utility.2":"utility.1"))
    return ml_equal(p->item_ids[i],side?ML_U_AUX_TURRET:ML_AUTO_TURRET_UTILITY_ID);
  break;
 }
 return 0;
}
#ifdef ML_TUNING
#include "ml_editor_sync.h"
#endif
static void ml_native_apply(HfMod*mod){
 if(!g_loaded)return;
 uint64_t signature=ml_native_profile_signature();
 if(g_native_profile_set && signature==g_native_profile_hash &&
    g_native_external_seen==ml_external_generation &&
    !__atomic_load_n(&g_native_refresh,__ATOMIC_ACQUIRE))return;
 g_native_profile_set=1;g_native_profile_hash=signature;g_native_external_seen=ml_external_generation;
 __atomic_store_n(&g_native_refresh,0u,__ATOMIC_RELEASE);
 if(!ml_native_restore(mod)){
  g_native_profile_set=0; /* never stack edits on an incompletely restored arm */
  return;
 }
#ifdef ML_TUNING
 ml_editor_apply(mod);
#endif
 const MlProfile *p=ml_native_profile();
 if(!p)return;
 uint64_t target_chassis=0;
 if(ml_equal(p->frame_id,"somethinglurks.frame.scout"))target_chassis=ML_SCOUT_ENTITY;
 else if(ml_equal(p->frame_id,"somethinglurks.frame.soldier"))target_chassis=ml_soldier_chassis();
 int assault=ml_equal(p->frame_id,"somethinglurks.frame.assault");
 if(assault)target_chassis=ml_assault_chassis();
 if(!target_chassis){g_native_profile_set=0;return;}
 MlPassiveRule rule=ml_native_profile_passives(p);
 MlReactorRule reactor=ml_profile_reactor(p);
 rule.health_mul*=reactor.core_health;
 int ok=0,fail=0;
 if(rule.utility_ammo_mul!=1.f){
  const HfField capacity=HF_FIELD(WeaponMagazine,capacity);
  for(int side=0;side<2;side++){
   const uint32_t *ready=side?&g_aux_turret_ready:&g_turret_ready;
   HfRef turret=side?g_aux_turret_private_entity:g_turret_private_entity;
   if(turret && __atomic_load_n(ready,__ATOMIC_ACQUIRE) && ml_turret_selected(side)){
    if(ml_native_scaled(mod,turret,capacity,rule.utility_ammo_mul,1,2047u))ok++;else fail++;
   }
  }
 }
 float turn=reactor.turn*rule.turn_mul;
 if(turn!=1.f){
  if(ml_native_scaled(mod,target_chassis,(HfField)HF_FIELD(Rotation,rotation_turn_speed),turn,0,1000000u))ok++;else fail++;
 }
 const HfHealth *hull=hf_record(mod,target_chassis,HfHealth);
 if(hull && hull!=hf_record(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,HfHealth)){
  ml_native_main_integrity(mod,target_chassis,hull,rule.armor_add,rule.health_mul,&ok,&fail);
  MlPassiveRule hull_zones=rule;
  if(assault)hull_zones.zone_health_mul*=2.f;
  ml_native_health_zones(mod,target_chassis,hull,reactor.module_health,hull_zones,&ok,&fail);
 }
 /* Apply host weapon tuning to unequipped pairs too. Only the local
    loadout receives its frame, reactor and passive bonuses. */
 int limit=2;
#ifdef ML_TUNING
 if(tune_live.count)limit+=sizeof tune_pairs/sizeof *tune_pairs*2;
 uint64_t edited_weapon_entities[2+sizeof tune_pairs/sizeof *tune_pairs*2]={0};
#else
 uint64_t edited_weapon_entities[2]={0};
#endif
 int edited_weapon_count=0;
 const MlPassiveRule base_rule=rule;
 for(int slot=0;slot<limit;slot++){
  const char*choice=slot<2?p->item_ids[slot]:NULL;
#ifdef ML_TUNING
  if(slot>=2){
   choice=tune_pairs[(slot-2)/2][slot%2];
   if(!tune_find(&tune_live,choice))continue;
  }
#endif
  if(!choice[0]||ml_equal(choice,"none"))choice=slot==0?ML_W_PATRIOT_ROCKET_L:ML_W_PATRIOT_GATLING_R;
  rule=slot<2?base_rule:ml_passive_rule(0);
#ifdef ML_TUNING
  tune_rule(&rule,tune_find(&tune_live,choice),1);
#endif
  const MlArsenalDef*d=ml_arsenal_find(choice);
  const struct MlExternalWeapon*ext=0;
  uint64_t entity=0;
  HfMod*reader=mod;
  int ammo_type=MLA_MAGAZINE;
  int ballistic=0;
  if(d){
   if(!d->ready||!d->entity)continue;
   entity=d->entity;ammo_type=d->ammo_type;ballistic=ml_native_ballistic(d);
  }else{
   /* The registry is game-thread-owned, and every provider must still own a
    * distinct feed record at the point of applying any passive. */
   for(int j=0;j<ml_external_count;j++){
    if(ml_external[j].ready&&ml_equal(choice,ml_external[j].id)){
     ext=&ml_external[j];break;
    }
   }
   uint32_t feed=0;
   if(!ext||
      !ml_external_verify(ext->owner,ext->entity,ext->donor,ext->kind,&feed))continue;
   if(!(ext->mask&(slot%2==0?ML_W_POSITION_LEFT:ML_W_POSITION_RIGHT)))continue;
   entity=ext->entity;reader=ext->owner;
   ammo_type=ext->kind==ML_W_FEED_ROUNDS?MLA_ROUNDS_FEED:MLA_MAGAZINE;
   ballistic=ml_external_ballistic(ext);
  }
  /* A provider may register a single private weapon for both compatible arm
   * positions. That entity's record is shared by the two mounts: applying
   * 1.25x twice would yield 1.5625x and corrupt the rollback baseline. */
  int already_edited=0;
  for(int j=0;j<edited_weapon_count;j++)if(edited_weapon_entities[j]==entity)already_edited=1;
  if(already_edited)continue;
  edited_weapon_entities[edited_weapon_count++]=entity;
  const HfHealth *own=hf_record(reader,entity,HfHealth);
  int borrowed_health=d && ml_heat_feed(ammo_type);
  const int at_mount=ammo_type==MLA_RAIL_FEED || ml_single_round_reload(ammo_type);
  const HfHealth *donor=hf_record(reader,d?(borrowed_health?MLA_GATLING:at_mount?MLA_LUMBERER_CANNON_R:d->base):ext->donor,HfHealth);
  if(own && donor && own!=donor){
   int frame_armor=slot<2 && assault?1:0;
   float arm_health=rule.arm_mul*(slot<2 && assault?2.5f:1.f);
   int bonus=rule.arm_armor_add+rule.distributed_armor_add+frame_armor;
   ml_native_main_integrity(mod,entity,own,bonus,(slot<2?reactor.arm_health:1.f)*arm_health,&ok,&fail);
   MlPassiveRule arm_zones=ml_passive_rule(0);
   arm_zones.zone_health_mul=arm_health;
   arm_zones.distributed_armor_add=rule.distributed_armor_add+frame_armor;
   ml_native_health_zones(mod,entity,own,1.f,arm_zones,&ok,&fail);
  }
  if((d && (ammo_type==MLA_DEFENSIVE || ammo_type==MLA_HEAT_FEED ||
            ammo_type==MLA_TESLA_FEED || ammo_type==MLA_CHEMICAL_FEED))||
     (ext && ext->kind==ML_W_FEED_DEFENSIVE))continue;
  const float ammo_scale=slot<2 && ml_single_round_reload(ammo_type)?ml_profile_reserve_mul(p,rule.ammo_mul):rule.ammo_mul;
  if(ammo_scale!=1.f && !(d && (ml_heat_feed(d->ammo_type) || ml_is_plasma_repeater(d)))){
   HfField f=ammo_type==MLA_ROUNDS_FEED?(HfField)HF_FIELD(WeaponRounds,starting_rounds):
    ml_single_round_reload(ammo_type)?(HfField)HF_FIELD(WeaponMagazine,starting_magazines):
    (HfField)HF_FIELD(WeaponMagazine,capacity);
   /* Gatling ammunition uses an 11-bit network field; cap all to 2047. */
   if(ml_native_scaled(mod,entity,f,ammo_scale,1,2047u))ok++;else fail++;
   if(ml_single_round_reload(ammo_type)){
    HfField max=HF_FIELD(WeaponMagazine,max_magazines);
    if(ml_native_scaled(mod,entity,max,ammo_scale,1,2047u))ok++;else fail++;
    double reserve=0;
    if(ml_native_get_number(mod,entity,f,&reserve))
     HF_API(mod)->log(mod,"EXOLAB HOWITZER: %s next-spawn reserve shells=%u",choice,(unsigned)reserve);
   }
   /* External rounds-fed weapons can maintain a second deployable reserve.
    * Their starting_rounds alone do not represent the full ammunition pool.
    * Both fields must be edited on the provider's private WeaponRounds record,
    * and both must be owned by EXOLab's reversible live-edit ledger.
    * Existing built-in arms and magazine-based external arms are untouched. */
   if(ext && ammo_type==MLA_ROUNDS_FEED){
    const HfWeaponRounds *rounds=hf_record(reader,entity,HfWeaponRounds);
    if(rounds){
     uint32_t spare_before=rounds->spare_rounds;
     if(ml_native_scaled(mod,entity,(HfField)HF_FIELD(WeaponRounds,spare_rounds),rule.ammo_mul,1,2047u)){
      double spare_after=0;
      ok++;
      if(ml_native_get_number(mod,entity,(HfField)HF_FIELD(WeaponRounds,spare_rounds),&spare_after))
       HF_API(mod)->log(mod,"EXOLAB PASSIVE ROUNDS: %s spare=%u -> %u (next spawn)",choice,(unsigned)spare_before,(unsigned)spare_after);
     }else fail++;
    }
   }
  }
  float global_rate=(slot<2?reactor.fire_rate:1.f)*rule.all_rate_mul;
  float rate=global_rate*(ballistic?rule.rate_mul:1.f);
  float velocity=rule.velocity_mul*(ballistic?rule.ballistic_velocity_mul:1.f);
  if(rate!=1.f || velocity!=1.f){
   const HfProjectileWeapon *pw=hf_record(reader,entity,HfProjectileWeapon);
   const HfProjectileWeapon *donor=hf_record(reader,d?d->base:ext->donor,HfProjectileWeapon);
   if(pw && donor && pw!=donor){
    int primary=pw->fire_rate[1]>0?1:(pw->fire_rate[0]>0?0:2);
    if(velocity!=1.f){
     HfField speed=HF_FIELD(ProjectileWeapon,speed_multiplier);
     double base=0;
     if(ml_native_get_number(mod,entity,speed,&base) && base>0.0 &&
        ml_native_scaled(mod,entity,speed,velocity,0,1000u))ok++;else fail++;
    }
    for(int mode=0;mode<3;mode++)if(rate!=1.f && pw->fire_rate[mode]>0.f && (global_rate!=1.f || mode==primary)){
     HfField f=HF_FIELD_AT(ProjectileWeapon,fire_rate,0);
     f.offset=(uint16_t)(f.offset+mode*sizeof(float));
     if(ml_native_scaled(mod,entity,f,rate,0,20000u))ok++;else fail++;
    }
   }
  }
  if(rule.spread_mul!=1.f){
   const HfWeaponData*w=hf_record(reader,entity,HfWeaponData);
   if(w){
    if(w->horizontal_spread>0){if(ml_native_scaled(mod,entity,(HfField)HF_FIELD(WeaponData,horizontal_spread),rule.spread_mul,0,10000u))ok++;else fail++;}
    if(w->vertical_spread>0){if(ml_native_scaled(mod,entity,(HfField)HF_FIELD(WeaponData,vertical_spread),rule.spread_mul,0,10000u))ok++;else fail++;}
   }
  }
 }

 HF_API(mod)->log(mod,"EXOLAB PASSIVE: %s edits=%d failed=%d profile=%d; private records only; next spawn",
  p->frame_id,ok,fail,g_active_profile);
 /* Refresh the UI's cached numbers after modifying private records. */
 __atomic_store_n(&g_scan_requested,1u,__ATOMIC_RELEASE);
}
#endif


