#include "../sdk/hellforge_mod.h"
#include <string.h>
#include <stdio.h>
#undef NDEBUG
#include <assert.h>
#define MLA_GATLING  UINT64_C(0x08F6089289C83D22)
enum {ML_PROJECTILE_FIRENODE_POSE_LIMIT=0x30,ML_W_POSITION_RIGHT=2};
typedef struct {const char *id; uint64_t base,entity; uint32_t base_capacity,position;} MlArsenalDef;
static int ml_arm_refuse(const MlArsenalDef *a,const char *why){assert(a && why);return 0;}
#define EXOLAB_TRACE_MGL 1
#include "../ml_mgl33.h"
static HfExplosionSettings vanilla={.damage=336,.shrapnel_count=18,.outer_radius=10.f},private,payload={.damage=702};
static HfProjectileSettings child={.type=501,.impact_explosion=461,.expiry_explosion=461};
static uintptr_t explosion(uint32_t t){return (uintptr_t)(t==461?&payload:t==8?&vanilla:&private);}
static HfProjectileSettings g={.type=500,.impact_explosion=99};
static HfWeaponData rifle={.fire_modes={1,3,2}},semi={.fire_modes={2}},automatic={.fire_modes={1}},data[3];
static HfProjectileWeapon gun[3];
static void *record(HfMod*m,HfRef e,const char*c,uint32_t layout,uint32_t size){
 if(e==HF_ENTITY_AR23_LIBERATOR)return &rifle;
 if(e==HF_ENTITY_R63_DILIGENCE)return &semi;
 if(e==MLA_GATLING)return &automatic;
 assert(e<3);
 return size==sizeof(HfWeaponData)?(void*)&data[e]:(void*)&gun[e];
}
static void logger(HfMod*m,const char*f,...){}
static uintptr_t row(uint32_t t){return (uintptr_t)(t==501?&child:&g);}
static int rd(uintptr_t a,void*b,size_t n){memcpy(b,(void*)a,n);return 0;}
static int wr(uintptr_t a,const void*b,size_t n){memcpy((void*)a,b,n);return 0;}
static uint64_t hash(const char*n){assert(!strcmp(n,"muzzle"));return 747556395ull<<32;}
int main(void){
 static const HfApi api={.log=logger,.record=record,.read=rd,.write=wr,.resource_hash=hash,.projectile_row=row,.explosion_row=explosion};
 const HfApi *p=&api;
 HfMod*m=(HfMod*)&p;
 uint32_t id=8;memcpy(&vanilla,&id,4);id=210;memcpy(vanilla._unknown_54,&id,4);private=vanilla;
 ml_mgl_primary=private.damage=701;ml_mgl_fragment=702;ml_mgl_child_blast=461;ml_mgl_child=501;
 memcpy(&payload,&ml_mgl_child_blast,4);
 ml_mgl_cluster=8;assert(!ml_mgl_cap_cluster(m));
 ml_mgl_cluster=460;assert(!ml_mgl_cap_cluster(m));
 memcpy(&private,&ml_mgl_cluster,4);
 ml_mgl_round=499;assert(!ml_mgl_prepare(m) && g.impact_explosion==99);
 ml_mgl_round=500;ml_mgl_ready=ml_mgl_prepare(m);
 assert(ml_mgl_ready && !g.impact_explosion && g.expiry_explosion==460 && g.lifetime==2 && g.velocity==30.f && g.ricochets==8);
 assert(vanilla.shrapnel_count==18 && private.shrapnel_count==4 && private.damage==701 && vanilla.damage==336 && private.outer_radius==10.f);
 memcpy(&id,private._unknown_54,4);assert(id==501 && ml_mgl_cap_cluster(m));
 memcpy(&id,vanilla._unknown_54,4);assert(id==210);
 child.expiry_explosion=44;assert(!ml_mgl_cap_cluster(m));child.expiry_explosion=461;
 HfExplosionEvent event={.type=8};ml_mgl_observe(m,&event,NULL);assert(!ml_mgl_detonations);
 event.type=460;for(int k=0;k<6;k++)ml_mgl_observe(m,&event,NULL);assert(ml_mgl_detonations==6);
 for(unsigned i=1;i<=2;i++){
  MlArsenalDef arm={"test",0,i,0,i};
  data[i].sway=3.f;
  float angle=45.f;
  memcpy(gun[i]._unknown_30,&angle,4);
  HfWeaponMagazine mag={0};
  assert(ml_mgl_configure(m,&arm,&mag));
  assert(mag.capacity==45 && arm.base_capacity==45 && gun[i].projectile==500 && gun[i].fire_node==747556395);
  memcpy(&angle,gun[i]._unknown_30,4);
  assert(angle==0 && data[i].sway==0 && ml_mgl_units[i-1]==i);
  assert(data[i].burst_rounds==3 && !data[0].burst_rounds && !gun[0].projectile);
  for(int j=0;j<3;j++)assert(data[i].fire_modes[j]==3 && gun[i].fire_rate[j]==900);
  for(int j=0;j<32;j++)assert(mag.pattern[j]==500);
 }
 puts("MGL-33 simulated SDK rows passed");
}
