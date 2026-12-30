#include <assert.h>
#include <string.h>
#include "../sdk/hellforge_mod.h"
#include "../sdk/hellforge_globals.h"
#include "../sdk/hellforge_components.h"

static uint32_t ml_coop_role;
static float ml_coop_clock;
static int ml_coop_from_host(HfMod *mod,uint64_t peer){(void)mod;return peer==12;}
#include "../ml_coop_effects.h"

static HfDamageInfo damage={.id=700,.standard_damage=900,.status_1_type=2};
static HfExplosionSettings copies[ML_EFFECT_COUNT];
static HfExplosionSettings stock;
static HfExplosionQueue queue;
static HfExplosionQueue *queue_object=&queue;
static HfLoadoutPackage package={.package=100};
static unsigned copies_added,loaded,sent,queued,action=HF_ACT_WAITING;
static uint32_t last_type;

static uint32_t add_damage(HfMod *mod,const HfDamage *def){(void)mod;assert(def->base);return damage.id;}
static uint32_t add_explosion(HfMod *mod,const HfExplosion *def){
 (void)mod;
 assert(def->damage==damage.id && copies_added<ML_EFFECT_COUNT);
 copies[copies_added]=(HfExplosionSettings){.damage=damage.id,.inner_radius=2,.outer_radius=9,
                                             .shockwave_radius=12,.shrapnel_count=4};
 return 450+copies_added++;
}
static uintptr_t damage_row(uint32_t id){return id==damage.id?(uintptr_t)&damage:0;}
static uintptr_t explosion_row(uint32_t id){
 return id>=450 && id<450+ML_EFFECT_COUNT?(uintptr_t)&copies[id-450]:(uintptr_t)&stock;
}
static int read_mem(uintptr_t addr,void *dst,size_t n){memcpy(dst,(void*)addr,n);return 0;}
static int write_mem(uintptr_t addr,const void *src,size_t n){memcpy((void*)addr,src,n);return 0;}
static uint64_t request(void *q,const float *point,uint32_t type,uint32_t source,uint32_t owner,
                        uint64_t credit,uint64_t a7,uint64_t a8,uint64_t a9,uint64_t a10,uint64_t a11,
                        uint64_t a12,uint64_t a13,uint64_t a14,uint64_t a15){
 (void)a7;(void)a8;(void)a10;(void)a11;(void)a12;(void)a13;(void)a14;(void)a15;
 assert(q==&queue && point[0]==30 && !source && !owner && !credit && a9==1);
 last_type=type;queued++;
 return 0;
}
static uintptr_t function(HfMod *mod,const char *name){
 (void)mod;return !strcmp(name,"RequestExplosion")?(uintptr_t)request:0;
}
static uintptr_t global(HfMod *mod,const char *name){
 (void)mod;return !strcmp(name,"ExplosionQueue")?(uintptr_t)&queue_object:0;
}
static void *record(HfMod *mod,HfRef entity,const char *component,uint32_t layout,uint32_t size){
 (void)mod;(void)layout;
 assert(entity && !strcmp(component,"LoadoutPackageComponentData") && size==sizeof package);
 return &package;
}
static int load(HfMod *mod,uint64_t hash){
 (void)mod;assert(hash==package.package);return loaded?HF_PACKAGE_RESIDENT:HF_PACKAGE_LOADING;
}
static int explode(HfMod *mod,uint32_t type,const float *point){
 (void)mod;assert(type==HF_EXPLOSION_G4_GAS_DETONATION && point[0]==30);return action;
}
static int send(HfMod *mod,uint64_t to,const void *data,uint32_t bytes){
 (void)mod;const MlCoopEffect *msg=data;
 assert(to==HF_TO_ALL && bytes==sizeof *msg && msg->effect==ML_EFFECT_GAS);sent++;return 0;
}
static void log_event(HfMod *mod,const char *fmt,...){(void)mod;(void)fmt;}

int main(void){
 const HfApi api={.size=sizeof api,.add_damage=add_damage,.add_explosion=add_explosion,.damage_row=damage_row,
  .explosion_row=explosion_row,.read=read_mem,.write=write_mem,.function=function,.global=global,.record=record,
  .load_package=load,.spawn_explosion=explode,.send=send,.log=log_event};
 HfMod *mod=(HfMod *)&(const HfApi *){&api};
 ml_coop_effect_register(mod);
 ml_coop_effect_rows_ready(mod,HF_EVENT_PROJECTILES_READY,NULL);
 assert(copies_added==ML_EFFECT_COUNT && !damage.standard_damage && !damage.status_1_type);
 assert(!copies[ML_EFFECT_GAS].outer_radius && !copies[ML_EFFECT_GAS].shrapnel_count);
 const MlCoopEffect msg={ML_COOP_EFFECT_MESSAGE,ML_EFFECT_GAS,{30,40,50}};
 HfMessageEvent network={.from=99,.bytes=sizeof msg};
 memcpy(network.data,&msg,sizeof msg);
 ml_coop_role=HF_SESSION_HOST;
 ml_coop_effect_explode(mod,HF_EXPLOSION_G4_GAS_DETONATION,msg.point);
 assert(sent==0);
 action=HF_ACT_REQUESTED;
 ml_coop_effect_explode(mod,HF_EXPLOSION_G4_GAS_DETONATION,msg.point);
 assert(sent==1);
 ml_coop_role=HF_SESSION_JOINER;
 ml_coop_effect_receive(mod,&network);
 ml_coop_effect_tick(mod);
 assert(queued==0);
 network.from=12;
 ml_coop_effect_receive(mod,&network);
 ml_coop_effect_tick(mod);
 assert(queued==0);
 loaded=1;
 ml_coop_effect_tick(mod);
 ml_coop_effect_tick(mod);
 assert(queued==1 && last_type==450);
 ml_coop_effect_receive(mod,&network);
 copies[0].outer_radius=1.f;
 ml_coop_effect_tick(mod);
 assert(queued==1);
 ml_coop_effect_reset();
 return 0;
}
