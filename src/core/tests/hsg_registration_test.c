#include "sdk/hellforge_mod.h"
#include <assert.h>
#include <string.h>
#define ML_EXPANSION_PATH "somethinglurks/exolab/arms/"
#include "ml_hsg_types.h"
static HfProjectileSettings rounds[2];
static HfDamageInfo hits[2];
static unsigned nr,nd,invalid,missing;
static uint32_t add_d(HfMod*m,const HfDamage*d){
 assert(nd<2 && d->base==HF_DAMAGE_SG225_BREAKER);
 unsigned i=nd++;return hits[i].id=661+i;
}
static uint32_t add_p(HfMod*m,const HfProjectile*p){
 assert(nr<2 && p->base==HF_PROJECTILE_SG225_BREAKER && p->visual_from==68);
 unsigned i=nr++;rounds[i].damage=p->damage;rounds[i].mass=7.f;
 return rounds[i].type=361+i;
}
static uintptr_t pr(uint32_t id){
 if(id<361 || id>362){invalid++;return 0;}
 return id==missing?0:(uintptr_t)&rounds[id-361];
}
static uintptr_t dr(uint32_t id){assert(id==661||id==662);return (uintptr_t)&hits[id-661];}
static int rd(uintptr_t p,void*b,size_t n){memcpy(b,(void*)p,n);return 0;}
static int wr(uintptr_t p,const void*b,size_t n){memcpy((void*)p,b,n);return 0;}
static void report(HfMod*m,const char*fmt,...){}
int main(void){
 const HfApi api={.add_damage=add_d,.add_projectile=add_p,.damage_row=dr,.projectile_row=pr,.read=rd,.write=wr,.log=report};
 const HfApi *ptr=&api;HfMod *m=(HfMod*)&ptr;
 HfWeaponData base={.fire_ability=2677,.fire_ability_2=50,.recoil_climb_vertical=180.f};
 HfWeaponData own=base;
 assert(!hsg_mount_handling(&base,&base) && !hsg_mount_handling(&own,0));
 assert(hsg_mount_handling(&own,&base));
 assert(!own.fire_ability && !own.fire_ability_2 && own.recoil_climb_vertical==0.f);
 assert(base.fire_ability==2677 && base.fire_ability_2==50 && base.recoil_climb_vertical==180.f);
 HfProjectileSettings visual={.type=68,.mass=99,.velocity=385,.pellet_count=40,.damage=188,.impact_explosion=50,.expiry_explosion=66,.spawn_effect=123,.flight_effect=456};
 hsg_types(m);assert(hsg_rows(m,&visual) && !invalid);
 for(unsigned i=0;i<2;i++){
  assert(rounds[i].spawn_effect==123 && rounds[i].flight_effect==456);
  assert(rounds[i].velocity==500.f && !rounds[i].impact_explosion && !rounds[i].expiry_explosion);
  assert(rounds[i].mass==7.f && rounds[i].pellet_count==1 && hsg_count(i)==(i?12:36));
  assert(hits[i].standard_damage==(i?110:165) && hits[i].durable_damage==(i?70:53));
  assert(rounds[i].damage==hits[i].id && hits[i].armor_penetration[3]==(i?4:3));
 }
 missing=362;assert(!hsg_rows(m,&visual));missing=0;
 rounds[1].damage=661;assert(!hsg_rows(m,&visual));
 rounds[1].damage=662;assert(hsg_rows(m,&visual) && !invalid);
 assert(hsg_rows(m,NULL));
 return 0;
}
