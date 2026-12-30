#define __declspec(x)
#define __stdcall
#define ML_EXPORT
#include "../sdk/hellforge_mod.h"
#include "../sdk/hellforge_components.h"
#include "../sdk/hellforge_globals.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../ml_turret_runtime.h"

enum { SCOUT=1, SCOUT_P2, RIGHT, LEFT,
       FRAME=101, RIGHT_GUN, LEFT_GUN, OTHER_FRAME, OTHER_GUN };
static const HfEntityDef *definitions[2];
static HfWeaponMagazine magazine_defs[3];
static HfProjectileWeapon rate_defs[3];
static MlTurretEntity world_rows[]={
 {SCOUT,FRAME,11,21,1}, {RIGHT,RIGHT_GUN,12,22,1}, {LEFT,LEFT_GUN,13,23,1},
 {SCOUT_P2,OTHER_FRAME,14,24,1}, {RIGHT,OTHER_GUN,15,25,1}
};
static HfMountManager mount_manager;
static HfWeaponMagazines magazine_manager;
static void *mount_global=&mount_manager,*magazine_global=&magazine_manager,*dummy_global=&mount_manager;
static uint32_t mount_rows[2][6]={
 {UINT32_MAX,77,0,RIGHT_GUN,LEFT_GUN,0}, {0,0,OTHER_GUN,0,0,0}
};
static int rounds[]={0,710,699,0,600};
static uint32_t dead,removed,placed;
static unsigned placement_count;

unsigned exolab_chassis_frame(uint64_t resource){return resource==SCOUT || resource==SCOUT_P2;}
int exolab_rig_place_turret(HfMod *mod,uint32_t parent,uint32_t child,uint32_t socket){
 (void)mod;
 assert((parent==11 && child==12 && socket==ML_SOCKET_RIGHT) ||
        (parent==11 && child==13 && socket==ML_SOCKET_LEFT) ||
        (parent==14 && child==15 && socket==ML_SOCKET_RIGHT));
 placed|=1u<<(child-12);
 placement_count++;
 return 1;
}
int exolab_component_index(const HfApi *api,uintptr_t map,uint32_t entity,uint32_t *index){
 (void)api;
 if(map==(uintptr_t)&mount_manager+0x20 && (entity==FRAME || entity==OTHER_FRAME)){
  *index=entity==OTHER_FRAME;
  return 1;
 }
 return map==(uintptr_t)&magazine_manager.hash && (entity==RIGHT_GUN || entity==LEFT_GUN || entity==OTHER_GUN);
}
static HfRef register_entity(HfMod *mod,const HfEntityDef *definition){
 (void)mod;
 if(definition==definitions[0])return RIGHT;
 if(!definitions[0]){
  definitions[0]=definition;
  return RIGHT;
 }
 definitions[1]=definition;
 return LEFT;
}
static void *record(HfMod *mod,HfRef ref,const char *component,uint32_t layout,uint32_t size){
 (void)mod;(void)layout;(void)size;
 int i=ref==RIGHT?0:ref==LEFT?1:ref==ML_M103_GUN_UNIT?2:-1;
 if(i<0)return NULL;
 if(!strcmp(component,"WeaponMagazineComponentData"))return &magazine_defs[i];
 return !strcmp(component,"ProjectileWeaponComponentData")?&rate_defs[i]:NULL;
}
static uint8_t *lookup(uint32_t entity){
 if(entity<FRAME || entity>OTHER_GUN || !world_rows[entity-FRAME].entity)return NULL;
 return (uint8_t*)&world_rows[entity-FRAME];
}
static uint8_t is_dead(void *manager,uint32_t entity){(void)manager;return entity==dead;}
static void remove_entity(void *manager,uint32_t entity){
 (void)manager;
 assert(entity==RIGHT_GUN || entity==LEFT_GUN);
 removed|=1u<<(entity-RIGHT_GUN);
 world_rows[entity-FRAME].entity=0;
}
static int32_t get_rounds(void *manager,uint32_t entity){(void)manager;return rounds[entity-FRAME];}
static int32_t get_capacity(void *unused,uint32_t entity){(void)unused;(void)entity;return 750;}
static uintptr_t functions(HfMod *mod,const char *name){
 (void)mod;
 if(!strcmp(name,"EntityDescriptor"))return (uintptr_t)lookup;
 if(!strcmp(name,"IsDead"))return (uintptr_t)is_dead;
 if(!strcmp(name,"RemoveEntity"))return (uintptr_t)remove_entity;
 if(!strcmp(name,"MagazineRounds"))return (uintptr_t)get_rounds;
 if(!strcmp(name,"MagazineCapacity"))return (uintptr_t)get_capacity;
 return 0;
}
static uintptr_t globals(HfMod *mod,const char *name){
 (void)mod;
 if(!strcmp(name,"MountManager"))return (uintptr_t)&mount_global;
 if(!strcmp(name,"WeaponMagazines"))return (uintptr_t)&magazine_global;
 if(!strcmp(name,"HealthManager") || !strcmp(name,"EntityManager") || !strcmp(name,"WeaponManager"))
  return (uintptr_t)&dummy_global;
 return 0;
}
static int read_memory(uintptr_t address,void *out,size_t bytes){memcpy(out,(const void*)address,bytes);return 0;}
static void log_noop(HfMod *mod,const char *fmt,...){(void)mod;(void)fmt;}

int main(void){
 HfApi api={.size=sizeof api,.version=18,.read=read_memory,.log=log_noop,.register_entity=register_entity,
            .record=record,.function=functions,.global=globals};
 const HfApi *table=&api;
 HfMod *mod=(HfMod*)&table;
 for(int side=0;side<2;side++){
  magazine_defs[side].capacity=750;
  for(int i=0;i<3;i++)rate_defs[side].fire_rate[i]=800.f;
 }
 ml_turret_register(mod);
 assert(definitions[0] && definitions[1] && definitions[0]!=definitions[1]);
 assert(strcmp(definitions[0]->name,definitions[1]->name));
 ml_turret_entities_ready(mod,HF_EVENT_ENTITIES_READY,NULL);
 assert(exolab_auto_turret_resource()==RIGHT && exolab_aux_turret_resource()==LEFT);

 MlTurretGun trace={.entity=RIGHT_GUN};
 ml_turret_trace_cadence(mod,&trace,0,750,.075f);
 ml_turret_trace_cadence(mod,&trace,0,749,.075f);
 ml_turret_trace_cadence(mod,&trace,0,748,.075f);
 assert(!trace.cadence_logs && trace.burst_shots==2);
 for(unsigned i=0;i<4;i++)ml_turret_trace_cadence(mod,&trace,0,748,.075f);
 ml_turret_trace_cadence(mod,&trace,0,747,.075f);
 assert(trace.cadence_logs==1 && trace.burst_shots==1);
 ml_turret_trace_cadence(mod,&trace,0,750,.075f);
 assert(trace.cadence_logs==1 && !trace.burst_shots && trace.shot_gap==0.f);


 mount_manager.records=mount_rows;
 HfSpawnEvent spawned={.entity=FRAME,.resource=SCOUT,.network=21};
 ml_turret_spawn(mod,&spawned,NULL);
 spawned=(HfSpawnEvent){.entity=OTHER_FRAME,.resource=SCOUT_P2,.network=24};
 ml_turret_spawn(mod,&spawned,NULL);
 const int expected[2]={1,1};
 ml_turret_runtime_tick(mod,FRAME,expected,.016f);
 assert(placed==11 && !removed);
 assert(g_turret_status[0].valid && g_turret_status[0].rounds==710 && g_turret_status[0].capacity==750);
 assert(g_turret_status[1].valid && g_turret_status[1].rounds==699 && g_turret_status[1].capacity==750);
 assert(placement_count==3);
 ml_turret_runtime_tick(mod,FRAME,expected,.30f);
 assert(placement_count==5);
 ml_turret_runtime_tick(mod,FRAME,expected,.30f);
 assert(placement_count==5);
 rounds[LEFT_GUN-FRAME]--;
 ml_turret_runtime_tick(mod,FRAME,expected,.016f);
 assert(g_turret_status[0].rounds==710 && g_turret_status[1].rounds==698);

 ml_turret_runtime_tick(mod,0,expected,.016f);
 assert(!removed && !g_turret_status[0].show && !g_turret_status[1].show);
 dead=FRAME;
 world_rows[LEFT_GUN-FRAME].authority=0;
 ml_turret_runtime_tick(mod,0,expected,.016f);
 assert(removed==1);
 world_rows[LEFT_GUN-FRAME].authority=1;
 ml_turret_runtime_tick(mod,0,expected,.016f);
 assert(removed==3 && lookup(OTHER_GUN));
 puts("Independent M-103 definitions, shoulders and magazines. Destroyed frames remove their own authority-held turrets.");
 return 0;
}

