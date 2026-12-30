/* Offline ABI registration tests with a mock HellForge record provider.
 * Verifies correct manifest/side matching and private-record fail-closed. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../ml_api.h"
static int g_active_profile=-1;
#include "../ml_catalog.h"
static HfMod *g_mod;
static int dirty_requests;
static void ml_external_stats_dirty(void){dirty_requests++;}
#include "../ml_arsenal.h"

static HfWeaponData data,base;
static HfProjectileWeapon gun,original;
static HfProjectileSettings bolt;
static void *record(HfMod *mod,HfRef id,const char *name,uint32_t layout,uint32_t size){
 assert(id==123 || id==MLA_LUMBERER_CANNON_R);
 if(!strcmp(name,"WeaponDataComponentData"))return id==123?&data:&base;
 if(!strcmp(name,"ProjectileWeaponComponentData"))return id==123?&gun:&original;
 return NULL;
}
static void logline(HfMod*m,const char *s,...){}
static int get(uintptr_t a,void *d,size_t n){memcpy(d,(void*)a,n);return 0;}
static int put(uintptr_t a,const void *d,size_t n){memcpy((void*)a,d,n);return 0;}
static uint64_t hash(const char*n){return (uint64_t)ML_MGL_MUZZLE<<32;}
static uintptr_t projectile(uint32_t t){return (uintptr_t)&bolt;}
static int calls,fail;
static int fetch(HfMod*m,uint64_t pkg){
 assert(pkg==UINT64_C(0x6DB0C562C2BC10B3));calls++;
 return fail?0:calls==1?HF_PACKAGE_LOADING:HF_PACKAGE_RESIDENT;
}
static uint64_t mock_shield(HfMod *m,const HfEntityDef *e){
 assert(e->base==MLA_BREAKTHROUGH_SHIELD_L && e->own_all && e->set);
 assert(e->set[0].field.offset==offsetof(HfHealth,health) && e->set[0].value.number==800);
 return e->unit?102:101;
}
int main(void){
 {
  const HfApi shield_api={.register_entity=mock_shield};
  HfHealth vanilla={.health=800},left={.health=800},right={.health=800};
  HfEntity e={.name="shield_left",.base=MLA_BREAKTHROUGH_SHIELD_L};
  assert(ml_register_shield(NULL,&shield_api,&e,0)==101);
  e.name="shield_right";e.unit="mirror";assert(ml_register_shield(NULL,&shield_api,&e,1)==102);
  vanilla.health=4800;
  assert(ml_shield_valid(&left,&vanilla) && ml_shield_valid(&right,&vanilla));
  assert(!ml_shield_valid(&vanilla,&vanilla) && !ml_shield_valid(NULL,&vanilla));
  left.health=1200;
  assert(ml_shield_valid(&left,&vanilla) && right.health==800 && vanilla.health==4800);
 }
 HfApi api={0};api.record=record;api.read=get;api.write=put;api.resource_hash=hash;
 api.log=logline;api.load_package=fetch;api.projectile_row=projectile;
 struct {const HfApi *api;} fake={&api};g_mod=(HfMod*)&fake;
 ml_mgl_ready=1;ml_mgl_round=355;
 int tested=0;
 for(unsigned i=0;i<MLA_COUNT;i++){
  MlArsenalDef *a=&ml_arsenal[i];
  if(!strstr(a->id,"mgl33"))continue;
  a->entity=123;HfWeaponMagazine mag={0};
  assert(ml_mgl_configure(g_mod,a,&mag));
  assert(mag.capacity==45 && data.burst_rounds==3 && gun.projectile==355);
  for(int j=0;j<3;j++)assert(data.fire_modes[j]==3 && gun.fire_rate[j]==900.f);
  ml_mgl_ready=0;ml_mgl_problem="G-7 test";
  assert(!ml_mgl_configure(g_mod,a,&mag) && !strcmp(ml_arsenal_issues[i],"G-7 test"));
  ml_mgl_ready=1;tested++;
 }
 assert(tested==2 && !base.burst_rounds && !original.projectile);
 ml_gladius_ready=1;ml_gladius_round=bolt.type=359;ml_gladius_damage=bolt.damage=656;
 bolt.spawn_effect=1;bolt.flight_effect=2;
 ml_bolt_tick(g_mod,.01f);assert(calls==1 && !ml_bolt_warning);
 ml_bolt_tick(g_mod,.25f);assert(calls==1);
 ml_bolt_tick(g_mod,.8f);assert(calls==2 && !ml_bolt_warning);
 ml_bolt_tick(g_mod,2.f);assert(calls==2);
 ml_bolt_watch=(struct MlBoltWatch){0};fail=1;
 ml_bolt_tick(g_mod,.01f);assert(ml_bolt_warning==1 && ml_gladius_ready);
 bolt.flight_effect=0;ml_bolt_inspect(g_mod,"test");assert(ml_bolt_warning==2 && ml_gladius_ready);
 return 0;
}
