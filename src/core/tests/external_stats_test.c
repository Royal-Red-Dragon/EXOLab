/* Provider-weapon stat cache regression test: same verified source-backed
 * scanner as bundled arms, snapshot-owned text IDs, and fail-closed reread. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../ml_api.h"
static int g_active_profile=-1;
#include "../ml_catalog.h"
static HfMod*g_mod;
static int dirty_requests;
static void ml_external_stats_dirty(void){dirty_requests++;}
#include "../ml_arsenal.h"
#include "../ml_provenance.h"
static int ml_native_ledger(uint64_t entity,HfField field,double*orig,double*eff){
 (void)entity;(void)field;(void)orig;(void)eff;return 0;
}
static uint64_t ml_soldier_chassis(void){return 0;}
static HfRef ml_assault_chassis(void){return 0;}
#include "../ml_stats.h"
#define EXT_ID "somethinglurks.weapon.extended-gatling-right"
#define DONOR UINT64_C(0x08F6089289C83D22)
#define PRIVATE UINT64_C(0x1010101010101010)
static HfWeaponMagazine donor_record,own_record;
static HfHealth own_health;
static HfProjectileWeapon own_projectile;
static HfWeaponWindUp own_wind;
static HfWeaponData own_data;
static int alias_record;
static void* mock_record(HfMod*mod,HfRef id,const char*name,uint32_t layout,uint32_t size){
 (void)mod;(void)layout;(void)size;
 if(id==DONOR){
  if(!strcmp(name,"WeaponMagazineComponentData"))return &donor_record;
  return NULL;
 }
 if(id!=PRIVATE)return NULL;
 if(!strcmp(name,"WeaponMagazineComponentData"))return alias_record?&donor_record:&own_record;
 if(!strcmp(name,"HealthComponentData"))return &own_health;
 if(!strcmp(name,"ProjectileWeaponComponentData"))return &own_projectile;
 if(!strcmp(name,"WeaponWindUpComponentData"))return &own_wind;
 if(!strcmp(name,"WeaponDataComponentData"))return &own_data;
 return NULL;
}
static void mock_log(HfMod*mod,const char*fmt,...){(void)mod;(void)fmt;}
int main(void){
 HfApi api={0};api.record=mock_record;api.log=mock_log;
 struct {const HfApi*api;} fake_core={&api},fake_provider={&api};
 g_mod=(HfMod*)&fake_core;
 own_record.capacity=1500;own_record.max_magazines=4;own_record.starting_magazines=3;
 own_health.health=800;own_health.armor_118=3;
 own_projectile.fire_rate[1]=900.f;own_projectile.spinup_time=.15f;
 own_wind.wind_up_seconds=.23f;
 own_data.horizontal_spread=10.f;own_data.vertical_spread=8.f;
 ml_external_count=1;
 ml_external_copy(ml_external[0].id,EXT_ID);
 ml_external[0].entity=PRIVATE;
 ml_external[0].donor=DONOR;
 ml_external[0].kind=ML_W_FEED_MAGAZINE;
 ml_external[0].ready=1;
 ml_external[0].owner=(HfMod*)&fake_provider;
 assert(ml_stats_capture(g_mod));
 const MlArmStat*s=ml_stats_arm(EXT_ID);
 assert(s&&s->known&&s->ammo==1500&&s->magazines==4&&s->spare==3);
 assert(s->health==800&&s->armor==3&&s->rpm==900.f);
 assert(s->known_windup&&s->windup==.23f);
 assert(s->known_spread&&s->spread_h==10.f&&s->spread_v==8.f);
 assert(s->external==0); /* provider's weapon stats are its own neutral baseline */
 assert(ml_stats_view()->external_records==1&&ml_stats_is_external(EXT_ID));
 alias_record=1; /* clone now aliases donor: no unverified data in UI */
 assert(ml_stats_capture(g_mod));
 assert(ml_stats_arm(EXT_ID)==NULL);
 assert(ml_stats_view()->external_records==0&&!ml_stats_is_external(EXT_ID));
 puts("Provider stats: independent magazines, health, RPM, spread, windup, snapshot lookup and invalidation passed.");
 return 0;
}
