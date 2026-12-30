/* Third-party weapon native-passive integration, with a strict mock owner.
 * The source records are accessible only from their owner mod. Live edits
 * must belong to EXOLab and be reversible on profile changes. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include "../ml_api.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
static int g_active_profile=-1;
#include "../ml_catalog.h"
static HfMod*g_mod;
static int dirty_requests,g_loaded=1;
static uint32_t g_scan_requested;
static void ml_external_stats_dirty(void){dirty_requests++;}
#include "../ml_arsenal.h"
#include "../ml_provenance.h"
#define ML_AUTO_TURRET_UTILITY_ID "somethinglurks.utility.auto-defense-turret"
static uint64_t g_turret_private_entity,g_aux_turret_private_entity;
static uint32_t g_turret_ready,g_aux_turret_ready;
#include "../ml_native_passives.h"
#include "../ml_stats.h"
#include "../ml_weapon_preview.h"
#define EXT "somethinglurks.weapon.extended-gatling-right"
#define EXT_ENTITY UINT64_C(0x1010101010101010)
#define DONOR MLA_GATLING
#define ASSAULT_TEST 301u
static HfWeaponMagazine own_mag,donor_mag,turret_mag[2];
static HfWeaponData own_data,donor_data;
static HfProjectileWeapon own_pw,donor_pw;
static HfHealth own_health,donor_health,assault_health;
static int shared_data,shared_pw,deny_writes,sets,rollbacks;
static struct { const HfApi*api; } core_mod,provider_mod;
static HfRef assault_test_resource(void){return ASSAULT_TEST;}
void*GetModuleHandleA(const char*x){(void)x;return &assault_health;}
void*GetProcAddress(void*x,const char*y){(void)x;return !strcmp(y,"exolab_assault_chassis")?(void*)assault_test_resource:0;}
static void*records(HfMod*m,HfRef id,const char*type,uint32_t layout,uint32_t length){
 (void)layout;(void)length;
 if(id && (id==g_turret_private_entity || id==g_aux_turret_private_entity))
  return !strcmp(type,"WeaponMagazineComponentData")?&turret_mag[id==g_aux_turret_private_entity]:NULL;
 if(id==ASSAULT_TEST)return !strcmp(type,"HealthComponentData")?&assault_health:NULL;
 if(id!=EXT_ENTITY&&id!=DONOR)return NULL;
 if(id==EXT_ENTITY && m!=(HfMod*)&provider_mod)return NULL;
 if(!strcmp(type,"HealthComponentData"))return id==DONOR?&donor_health:&own_health;
 if(!strcmp(type,"WeaponMagazineComponentData"))return id==DONOR?&donor_mag:&own_mag;
 if(!strcmp(type,"WeaponDataComponentData"))return id==DONOR?&donor_data:(shared_data?&donor_data:&own_data);
 if(!strcmp(type,"ProjectileWeaponComponentData"))return id==DONOR?&donor_pw:(shared_pw?&donor_pw:&own_pw);
 return NULL;
}
static int read_live(HfMod*m,HfRef id,const HfField*f,HfLiveValue*output){
 (void)m;(void)id;(void)f;(void)output;return 0;
}
static int set_live(HfMod*m,HfRef id,const HfField*f,const HfValue*v,uint32_t flags){
 assert(m==(HfMod*)&core_mod && flags==0);
 if(id==g_turret_private_entity || id==g_aux_turret_private_entity){
  assert(!strcmp(f->component,"WeaponMagazineComponentData") &&
     f->offset==offsetof(HfWeaponMagazine,capacity));
  turret_mag[id==g_aux_turret_private_entity].capacity=v?(uint32_t)v->number:750u;
  return HF_APPLIES_RESPAWN;
 }
 if(id==ASSAULT_TEST){
  assert(v && !strcmp(f->component,"HealthComponentData") && f->type==HF_TYPE_I32);
  int32_t amount=(int32_t)v->number;
  memcpy((unsigned char*)&assault_health+f->offset,&amount,4);
  return HF_APPLIES_RESPAWN;
 }
 assert(id==EXT_ENTITY);
 if(deny_writes && v)return 0;
 const struct MlExternalWeapon*e=ml_native_provider(id);
 assert(e && ml_external_private_component(e,f->component));
 void*record=records((HfMod*)&provider_mod,id,f->component,0,0);
 if(!record)return 0;
 unsigned char*address=(unsigned char*)record+f->offset;
 if(!strcmp(f->component,"HealthComponentData")){
  if(v){
   int32_t n=(int32_t)v->number;
   memcpy(address,&n,sizeof n);
  }else memcpy(address,(const char*)&donor_health+f->offset,sizeof(int32_t));
 }else if(f->type==HF_TYPE_U32){
  uint32_t n=v?(uint32_t)v->number:1500;
  memcpy(address,&n,4);
 }else if(f->type==HF_TYPE_F32){
  float n=v?(float)v->number:(!strcmp(f->component,"WeaponDataComponentData")?
         (f->offset==(uint16_t)offsetof(HfWeaponData,horizontal_spread)?10.f:8.f):900.f);
  memcpy(address,&n,4);
 }else return 0;
 if(v)sets++;else rollbacks++;
 return HF_APPLIES_RESPAWN;
}
static void log_noop(HfMod*m,const char*fmt,...){(void)m;(void)fmt;}
static int approx(float a,float b){return fabsf(a-b)<0.02f;}
static void select_passives(const char*one,const char*two){
 ml_copy(g_profiles[0].item_ids[2],96,one);
 ml_copy(g_profiles[0].item_ids[3],96,two);
}
int main(void){
 HfApi api={0};api.record=records;api.get_live=read_live;
 api.set_live=set_live;api.log=log_noop;
 core_mod.api=provider_mod.api=&api;g_mod=(HfMod*)&core_mod;
 g_active_profile=0;g_profile_count=1;
 ml_copy(g_profiles[0].frame_id,96,"somethinglurks.frame.scout");
 ml_copy(g_frames[0].id,96,"somethinglurks.frame.scout");g_frame_count=1;
 g_frames[0].slots=5;
 ml_copy(g_frames[0].slot[4].id,96,"utility.2");
 assert(ml_profile_reserve_mul(g_profiles,1.f)==1.f);
 ml_copy(g_profiles[0].item_ids[4],96,ML_U_PACKHORSE);
 assert(ml_profile_reserve_mul(g_profiles,1.f)==1.5f && ml_profile_reserve_mul(g_profiles,2.f)==3.f);
 g_profiles[0].item_ids[4][0]=0;
 assert(ml_profile_reserve_mul(g_profiles,1.f)==1.f);
 g_frames[0].slots=4;
 ml_copy(g_frames[0].slot[2].kind,20,"passive");
 ml_copy(g_frames[0].slot[3].kind,20,"passive");
 ml_copy(g_profiles[0].item_ids[1],96,EXT);
 donor_mag.capacity=1350;own_mag.capacity=1500;
 donor_data.horizontal_spread=11.f;donor_data.vertical_spread=9.f;
 own_data.horizontal_spread=10.f;own_data.vertical_spread=8.f;
 donor_pw.fire_rate[1]=800.f;own_pw.fire_rate[1]=900.f;
 ml_external_count=1;ml_external_generation=1;
 struct MlExternalWeapon*e=&ml_external[0];
 ml_external_copy(e->id,EXT);e->entity=EXT_ENTITY;e->donor=DONOR;
 e->owner=(HfMod*)&provider_mod;e->kind=ML_W_FEED_MAGAZINE;
 e->mask=ML_W_POSITION_RIGHT;e->ready=1;
 /* Two independent combat passives, then idempotent stable profile. */
 select_passives("somethinglurks.passive.internal-magazine","somethinglurks.passive.advanced-ballistic-feed");
 ml_native_apply(g_mod);
 assert(own_mag.capacity==1875 && approx(own_pw.fire_rate[1],1080.f));
 assert(donor_mag.capacity==1350 && approx(donor_pw.fire_rate[1],800.f));
 assert(ml_stats_capture(g_mod));
 const MlArmStat*stat=ml_stats_arm(EXT);
 assert(stat && stat->known && stat->ammo==1875 && approx(stat->base_ammo,1500.f));
 assert(approx(stat->rpm,1080.f) && approx(stat->base_rpm,900.f));
 assert(stat->preview_mask==(MLPV_AMMO|MLPV_RATE|MLPV_SPREAD_H|MLPV_SPREAD_V));
 /* The saved engine stat is 1875/1080. A new UNSAVED draft with only
  * gyroscopic stabilisers must start from 1500/900, not stack on the edit. */
 int no_preview_writes=sets;
 MlPassiveRule gyro=ml_passive_rule("somethinglurks.passive.gyroscopic-stabilisers");
 MlWeaponPreview previous=ml_weapon_preview(stat,&gyro,0);
 assert(approx(previous.ammo,1875.f)&&approx(previous.rpm,1080.f));
 MlWeaponPreview draft=ml_weapon_preview(stat,&gyro,1);
 assert(approx(draft.ammo,1500.f)&&approx(draft.rpm,900.f));
 assert(approx(draft.spread_h,7.f)&&approx(draft.spread_v,5.6f));
 assert(sets==no_preview_writes); /* UI projection cannot write gameplay data. */
 MlPassiveRule bulk=ml_passive_rule("somethinglurks.passive.bulk-internal-magazine");
 draft=ml_weapon_preview(stat,&bulk,1);
 assert(approx(draft.ammo,2047.f)); /* 1500 * 1.5 capped at 2047 */
 MlPassiveRule both=ml_passive_merge(ml_passive_rule("somethinglurks.passive.internal-magazine"),
                                  ml_passive_rule("somethinglurks.passive.advanced-ballistic-feed"));
 draft=ml_weapon_preview(stat,&both,1);
 assert(approx(draft.ammo,1875.f)&&approx(draft.rpm,1080.f)); /* no double boost */
 assert(ml_native_ledger(EXT_ENTITY,(HfField)HF_FIELD(WeaponMagazine,capacity),NULL,NULL));
 int oldsets=sets;ml_native_apply(g_mod);assert(sets==oldsets);
 /* Replace ammo bonus with accuracy: rollback previous writes and reapply. */
 select_passives("somethinglurks.passive.gyroscopic-stabilisers","somethinglurks.passive.advanced-ballistic-feed");
 ml_native_apply(g_mod);
 assert(own_mag.capacity==1500&&approx(own_pw.fire_rate[1],1080.f));
 assert(approx(own_data.horizontal_spread,7.f)&&approx(own_data.vertical_spread,5.6f));
 assert(approx(donor_data.horizontal_spread,11.f)&&rollbacks>=2);
 assert(ml_stats_capture(g_mod));
 stat=ml_stats_arm(EXT);
 assert(stat&&stat->ammo==1500&&approx(stat->spread_h,7.f)&&approx(stat->base_spread_h,10.f));
 /* Roll back before simulating a provider changing its component layout. */
 select_passives("","");
 ml_native_apply(g_mod);
 assert(approx(own_pw.fire_rate[1],900.f));
 assert(approx(own_data.horizontal_spread,10.f));
 /* A provider record aliased to a donor must be skipped even with set_live. */
 shared_data=1;
 assert(ml_stats_capture(g_mod));
 stat=ml_stats_arm(EXT);
 assert(stat&&!(stat->preview_mask&(MLPV_SPREAD_H|MLPV_SPREAD_V)));
 draft=ml_weapon_preview(stat,&gyro,1);
 assert(approx(draft.spread_h,stat->spread_h)&&approx(draft.spread_v,stat->spread_v));
 select_passives("somethinglurks.passive.gyroscopic-stabilisers","");
 ml_native_apply(g_mod);
 assert(approx(donor_data.horizontal_spread,11.f) && approx(donor_data.vertical_spread,9.f));
 select_passives("","");ml_native_apply(g_mod);shared_data=0;
 shared_pw=1;
 assert(ml_stats_capture(g_mod));
 stat=ml_stats_arm(EXT);
 assert(stat&&!(stat->preview_mask&MLPV_RATE));
 draft=ml_weapon_preview(stat,&both,1);
 assert(approx(draft.rpm,stat->rpm));
 select_passives("somethinglurks.passive.advanced-ballistic-feed","");
 ml_native_apply(g_mod);
 assert(approx(donor_pw.fire_rate[1],800.f)&&approx(own_pw.fire_rate[1],900.f));
 select_passives("","");ml_native_apply(g_mod);shared_pw=0;
 /* A provider registering after a profile has already been processed must
  * trigger passives even when the profile itself has not changed. */
 e->ready=0;ml_external_generation++;
 select_passives("somethinglurks.passive.advanced-ballistic-feed","");
 ml_native_apply(g_mod);
 assert(approx(own_pw.fire_rate[1],900.f));
 e->ready=1;ml_external_generation++;
 ml_native_apply(g_mod);
 assert(approx(own_pw.fire_rate[1],1080.f));
 /* Refused engine edits never create a fake ledger or UI bonus. */
 deny_writes=1;
 select_passives("somethinglurks.passive.internal-magazine","");
 ml_native_apply(g_mod);
 assert(own_mag.capacity==1500 && !ml_native_ledger(EXT_ENTITY,(HfField)HF_FIELD(WeaponMagazine,capacity),NULL,NULL));
 deny_writes=0;g_active_profile=-1;
 ml_native_apply(g_mod);
 assert(own_mag.capacity==1500&&approx(own_pw.fire_rate[1],900.f));
 /* A high-armor arm and a late populated zone independently spill into HP. */
 donor_health.health=donor_health.constitution=1000;
 donor_health.armor_118=8;
 donor_health.zone_36_health=donor_health.zone_36_constitution=400;
 donor_health.zone_36_armor=7;
 own_health=donor_health;
 g_active_profile=0;
 select_passives("somethinglurks.passive.dreadnought-protocol","somethinglurks.passive.heavy-composite-plating");
 ml_native_apply(g_mod);
 assert(own_health.armor_118==6 && own_health.health==1680 && own_health.constitution==1680);
 assert(own_health.zone_36_armor==6 && own_health.zone_36_health==644 && own_health.zone_36_constitution==644);
 assert(donor_health.health==1000 && donor_health.zone_36_armor==7 && donor_health.zone_36_health==400);
 ml_native_apply(g_mod);
 assert(own_health.health==1680 && own_health.zone_36_health==644);
 select_passives("","");
 ml_native_apply(g_mod);
 assert(own_health.armor_118==6 && own_health.health==1100 && own_health.zone_36_health==420 && own_health.zone_36_armor==6);
 g_active_profile=-1;
 ml_native_apply(g_mod);
 assert(own_health.health==1000 && own_health.zone_36_health==400 && own_health.zone_36_armor==7);
 g_active_profile=0;

 /* The same utility passive boosts both independent native M-103 feeds.
  * Removing one mount rolls its bonus back and preserves the other. */
 g_turret_private_entity=101;g_aux_turret_private_entity=102;
 g_turret_ready=g_aux_turret_ready=1;
 turret_mag[0].capacity=turret_mag[1].capacity=750;
 g_frames[0].slots=6;
 ml_copy(g_frames[0].slot[4].id,96,"utility.1");
 ml_copy(g_frames[0].slot[5].id,96,"utility.2");
 ml_copy(g_profiles[0].item_ids[4],96,ML_AUTO_TURRET_UTILITY_ID);
 ml_copy(g_profiles[0].item_ids[5],96,ML_U_AUX_TURRET);
 select_passives("somethinglurks.passive.expanded-utility-reservoir","");
 ml_native_apply(g_mod);
 assert(turret_mag[0].capacity==1125 && turret_mag[1].capacity==1125);
 g_profiles[0].item_ids[4][0]=0;
 ml_native_apply(g_mod);
 assert(turret_mag[0].capacity==750 && turret_mag[1].capacity==1125);
 select_passives("","");
 ml_native_apply(g_mod);
 assert(turret_mag[0].capacity==750 && turret_mag[1].capacity==750);

 ml_copy(g_frames[0].id,96,"somethinglurks.frame.assault");
 ml_copy(g_profiles[0].frame_id,96,"somethinglurks.frame.assault");
 assault_health.health=assault_health.constitution=6400;
 assault_health.zone_6_health=assault_health.zone_6_constitution=10;
 assault_health.armor_118=6;assault_health.zone_6_armor=1;
 donor_health.armor_118=5;own_health=donor_health;
 ml_native_apply(g_mod);
 assert(assault_health.health==6400 && assault_health.zone_6_health==20 &&
        assault_health.zone_6_constitution==20);
 assert(own_health.health==2500 && own_health.constitution==2500 && own_health.armor_118==6);
 assert(own_health.zone_36_health==1100 && own_health.zone_36_armor==6);
 assert(donor_health.health==1000 && donor_health.armor_118==5);
 puts("Provider passives and live preview: baseline projection, draft rollback, private eligibility, donor isolation, engine refusal passed.");
 return 0;
}

