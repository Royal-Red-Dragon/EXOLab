#include "sdk/hellforge_mod.h"
#include "ml_hsg_shot.h"
#include "ml_hsg_rules.h"
#include <assert.h>
#include <string.h>
#include "sdk/hellforge_components.h"
enum {MLA_COUNT=9};
static struct {uint64_t base,entity;} ml_arsenal[MLA_COUNT];
#include "ml_gr8_backblast.h"
static HfDamageInfo stock_damage={.id=319,.standard_damage=88,.durable_damage=71,.demolition=3,.stagger=77,.push_force=23};
static HfDamageInfo cloned={.id=711};
static HfExplosionSettings stock_fx={.damage=319,.inner_radius=1,.outer_radius=4,.shockwave_radius=8},fx;
static uintptr_t get_damage(uint32_t id){return id==319?(uintptr_t)&stock_damage:id==711?(uintptr_t)&cloned:0;}
static uintptr_t get_fx(uint32_t id){return id==307?(uintptr_t)&stock_fx:id==511?(uintptr_t)&fx:0;}
static int read_row(uintptr_t a,void*d,size_t n){memcpy(d,(void*)a,n);return 0;}
static int write_row(uintptr_t a,const void*s,size_t n){assert(a==(uintptr_t)&cloned);memcpy((void*)a,s,n);return 0;}
static uint32_t new_damage(HfMod*m,const HfDamage*d){return 711;}
static uint32_t new_fx(HfMod*m,const HfExplosion*d){
 assert(d->base==307 && d->damage==711);
 fx=stock_fx;fx.damage=711;return 511;
}
static void log_msg(HfMod*m,const char*s,...){}
static unsigned forwarded,last_type,last_source;
static uint64_t passthrough(void *q,const float *p,uint32_t t,uint32_t src,uint32_t owner,uint64_t creditor,
 uint64_t a7,uint64_t a8,uint64_t a9,uint64_t a10,uint64_t a11,uint64_t a12,uint64_t a13,uint64_t a14,uint64_t a15){
 assert(owner==686 && creditor==99 && a9==1 && a15==7);
 forwarded++;last_type=t;last_source=src;return 42;
}
static HfFn_RequestExplosion assault_explosion_next=passthrough;
static HfMod *assault_fire_mod;
static uint32_t assault_blasts_ready,assault_contact_reported=1;
static struct {unsigned donor,blast;} assault_contact[2]={{111,222},{113,224}};
static int assault_own_chassis(HfMod*m,uint32_t source){return source==833;}
#include "../../assault_explosion.h"
static uint64_t request(unsigned t,unsigned src){
 return assault_explosion(0,0,t,src,686,99,0,0,1,0,0,0,0,0,7);
}
int main(void){
 const unsigned back=HF_EXPLOSION_GR8_RECOILLESS_RIFLE_BACKBLAST;
 assert(back==307 && request(back,834)==42);
 const HfApi api={.size=sizeof api,.read=read_row,.write=write_row,.damage_row=get_damage,
  .explosion_row=get_fx,.add_damage=new_damage,.add_explosion=new_fx,.log=log_msg};
 HfMod *mod=(HfMod *)&(const HfApi *){&api};
 gr8_register(mod);gr8_ready(mod,HF_EVENT_PROJECTILES_READY,NULL);
 assert(gr8_live==511 && !cloned.standard_damage && !cloned.durable_damage && !cloned.demolition);
 assert(cloned.stagger==77 && cloned.push_force==23 && stock_damage.standard_damage==88 && stock_damage.durable_damage==71);
 assert(stock_fx.damage==319 && fx.shockwave_radius==8 && fx.outer_radius==4);
 for(unsigned i=0;i<8;i++){
  ml_arsenal[i].base=HF_ENTITY_GR8_RECOILLESS_RIFLE;ml_arsenal[i].entity=1000+i;
  gr8_fire=(Gr8Fire){1000+i,834+i};
  assert(request(back,834+i)==42 && last_type==511);
  assert(request(back,844+i)==42 && last_type==307);
  assert(request(123,834+i)==42 && last_type==123);
 }
 ml_arsenal[8].entity=2000;
 gr8_fire=(Gr8Fire){2000,834};
 assert(request(back,834)==42 && last_type==307);
 gr8_fire=(Gr8Fire){HF_ENTITY_GR8_RECOILLESS_RIFLE,834};
 assert(request(back,834)==42 && last_type==307);
 fx.damage=319;gr8_ready(mod,HF_EVENT_PROJECTILES_READY,NULL);
 gr8_fire=(Gr8Fire){1000,834};
 assert(!gr8_live && request(back,834)==0);
 gr8_fire=(Gr8Fire){0};
 for(unsigned arm=834;arm<=835;arm++)for(unsigned mode=0;mode<2;mode++){
  HsgShot shot={.weapon=arm,.mode=mode};hsg_current=&shot;
  unsigned before=forwarded;
  for(unsigned i=0;i<hsg_count(mode);i++)assert(request(back,arm)==0);
  assert(shot.backblasts==(mode?12:36) && forwarded==before);
  assert(request(back,1669-arm)==42 && last_source==1669-arm);
  assert(request(back,0)==42 && request(back,833)==42);
  assert(request(HF_EXPLOSION_GR8_RECOILLESS_RIFLE_IMPACT,arm)==42 && last_type==HF_EXPLOSION_GR8_RECOILLESS_RIFLE_IMPACT);
  assault_blasts_ready=1;
  assert(request(111,833)==42 && last_type==222);
  assert(request(111,arm)==42 && last_type==111);
  hsg_current=0;
  assert(request(back,arm)==42 && last_type==back);
 }
}
