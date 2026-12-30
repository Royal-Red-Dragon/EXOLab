#include "../../exolab_drumbeat.c"
#undef NDEBUG
#include <assert.h>
static HfProjectileWeapon gun;
static HfWeaponMagazine belt;
static HfWeaponData handling;
static HfUnit visual;
static HfProjectileSettings shot;
static HfDamageInfo damage;
static const char *issue;
void exolab_arm_problem(const char *id,const char *why){issue=why;}
uint64_t exolab_chin_mg_resource(void){return 0;}
const MlArsenalApi *mechlab_get_arsenal_api(uint32_t abi){return NULL;}
static void *record(HfMod *mod,HfRef id,const char *name,uint32_t layout,uint32_t size){
 if(id!=123)return NULL;
 if(!strcmp(name,"WeaponDataComponentData"))return &handling;
 if(!strcmp(name,"ProjectileWeaponComponentData"))return &gun;
 if(!strcmp(name,"WeaponMagazineComponentData"))return &belt;
 if(!strcmp(name,"UnitComponentData"))return &visual;
 return NULL;
}
static void logline(HfMod*m,const char *s,...){}
static uint64_t hash(const char*n){return 42;}
static uintptr_t projectile(uint32_t t){assert(t==500);return (uintptr_t)&shot;}
static uintptr_t dmg(uint32_t t){assert(t==600);return (uintptr_t)&damage;}
int main(void){
 HfApi api={0};api.record=record;api.resource_hash=hash;api.log=logline;
 api.projectile_row=projectile;api.damage_row=dmg;
 struct {const HfApi *api;} fake={&api};HfMod *mod=(HfMod*)&fake;
 assert(HMG_ROUND==275);
 shot.type=round_id=500;shot.damage=damage.id=damage_id=600;
 assert(!configure_round(mod));
 shot.damage=202;assert(strstr(configure_round(mod),"damage"));shot.damage=600;
 HfProjectileWeapon coax={.projectile=202};
 HfWeaponMagazine feed={.first_projectile=202,.pattern={202,202}};
 for(unsigned i=0;i<2;i++){
  arms[i].entity=123;visual.unit=42;
  assert(configure_arm(mod,&arms[i],&coax,&feed));
  assert(gun.projectile==500 && gun.weapon_function_projectile_type==500 && belt.first_projectile==500);
  assert(belt.pattern[1]==500 && belt.capacity==800 && gun.fire_rate[0]==500);
  assert(coax.projectile==202 && feed.pattern[1]==202);
  visual.unit=0;assert(!configure_arm(mod,&arms[i],&coax,&feed) && strstr(issue,"model ID"));
 }
 return 0;
}
