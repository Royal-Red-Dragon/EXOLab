#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <string.h>

#define ml_equal(a,b) (!strcmp((a),(b)))
#include "../ml_stratagem_launcher.h"

static uint32_t permissions_a[5];
static uint32_t permissions_b[5];
static uint32_t permissions_shared[5];
static unsigned writes;

static uintptr_t mock_vehicle(const char *component,uint64_t resource,uint32_t *stride){
 assert(!strcmp(component,"VehicleComponentData"));
 *stride=resource==3?0:0xe78;
 uint32_t *permissions=resource==1?permissions_a:resource==2?permissions_b:permissions_shared;
 return (uintptr_t)permissions-0xd90;
}
static int mock_read(uintptr_t address,void *out,size_t size){
 memcpy(out,(const void *)address,size);
 return 0;
}
static int mock_set(HfMod *mod,uintptr_t address,uint32_t before,uint32_t after){
 (void)mod;
 uint32_t *current=(uint32_t *)address;
 if(*current!=before && *current!=after)return 1;
 *current=after;
 writes++;
 return 0;
}
static void mock_log(HfMod *mod,const char *fmt,...){(void)mod;(void)fmt;}


static unsigned throws;
static uintptr_t player_global;
static uintptr_t mock_global(HfMod *mod,const char *name){
 (void)mod;
 return !strcmp(name,"PlayerManager")?(uintptr_t)&player_global:0;
}
static int mock_write(uintptr_t address,const void *value,size_t size){
 memcpy((void *)address,value,size);
 return 0;
}
static uintptr_t mock_throw(void *context,uint32_t entity,uint32_t action){
 (void)context;(void)entity;(void)action;
 return ++throws;
}

int main(void){
 HfApi api={.size=sizeof api,.global=mock_global,.write=mock_write,.read=mock_read,.write_u32_if=mock_set,.component_record=mock_vehicle,.log=mock_log};
 HfMod *mod=(HfMod *)&(const HfApi *){&api};
 permissions_a[0]=1;
 permissions_b[0]=2;
 assert(!ml_launcher_prepare(mod,1) && writes==0);
 uintptr_t empty_beacon_manager=0;
 ml_launcher_beacon_global=(uintptr_t)&empty_beacon_manager;
 ml_launcher_original_throw=mock_throw;
 assert(ml_launcher_prepare(mod,1) && permissions_a[1]==5 && writes==1);
 assert(ml_launcher_prepare(mod,1) && writes==1);
 assert(ml_launcher_prepare(mod,2) && permissions_a[1]==0 && permissions_b[1]==5 && writes==3);
 assert(!ml_launcher_prepare(mod,0) && permissions_b[1]==0 && writes==4);
 assert(permissions_a[0]==1 && permissions_b[0]==2);
 uint32_t context[0x840/4]={0}, unrelated[1]={0};
 uint32_t *selection=context+0x2c/4;
 ml_launcher_context=(uintptr_t)context;
 ml_launcher_mod=mod;
 ml_launcher_avatar=17;
 ml_launcher_mount=41;
 selection[0]=99;
 selection[1]=8;
 selection[2]=context[0x83c/4]=31;
 assert(ml_launcher_throw(context,17,0)==1 && throws==1);
 assert(ml_launcher_throw(context,17,0)==0 && throws==1);
 assert(ml_launcher_throw(unrelated,22,0)==2 && throws==2);
 ml_launcher_finish(mod,.5f);
 assert(selection[0]==0 && ml_launcher_throw_wait<=0.f);
 selection[0]=100;
 selection[2]=30;
 assert(ml_launcher_throw(context,17,0)==0 && throws==2 && selection[0]==0);
 /* Mirror the engine's one occupied beacon slot and verify the native
    feedback record and avatar selection are committed together. */
 struct {uint64_t resource;uint32_t entity;} owner={ML_LAUNCHER_BEACON,7};
 uintptr_t owners[]={ (uintptr_t)&owner };
 uint32_t tuple[]={99,8,32,22};
 uint32_t entries[][2]={{7,0}};
 uint32_t replica[10]={0};
 uintptr_t manager[0x68/sizeof(uintptr_t)]={0};
 manager[0x30/8]=(uintptr_t)entries;
 uint32_t map_params[]={1,UINT32_MAX,1};
 memcpy((char*)manager+0x38,map_params,sizeof map_params);
 manager[0x48/8]=(uintptr_t)owners;
 manager[0x50/8]=(uintptr_t)tuple;
 manager[0x60/8]=(uintptr_t)replica;
 ml_launcher_peer=1234;
 empty_beacon_manager=(uintptr_t)manager;
 selection[0]=99;
 selection[2]=context[0x83c/4]=32;
 assert(ml_launcher_throw(context,17,0)==3 && selection[0]==99 && !replica[2]);
 tuple[3]=17;
 ml_launcher_finish(mod,.01f);
 assert(selection[0]==0 && !ml_launcher_throw_wait);
 assert(replica[2]==99 && replica[4]==1234 && replica[6]==8);
 assert(ml_launcher_last_beacon==7);
 ml_launcher_reset();
 assert(!ml_launcher_mount && !ml_launcher_context && !ml_launcher_throw_wait);
 return 0;
}
