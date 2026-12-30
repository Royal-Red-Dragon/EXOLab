#ifndef _WIN32
#define __declspec(x)
#define __stdcall
#endif
#include "../sdk/hellforge_mod.h"
#include "../sdk/hellforge_components.h"
#include <assert.h>
#include <string.h>

static HfRef g_chassis;
#include "../../frames/player_chassis.h"

static const HfSet balance[]={{HF_FIELD(Health,health),HF_I32(1200)},{0}};
static const HfEntityDef base={
 .size=sizeof base,.name="somethinglurks/scout031/custom/chassis",
 .base=HF_ENTITY_EXO45_PATRIOT_EXOSUIT,.unit="scout/staging",.own_all=1,
 .set=balance,.title="Scout Frame",.designation="EXO-45S"
};
static unsigned added,sets,mounts,missing_slot;
static HfUnit units[EXOLAB_SQUAD_SIZE];
static HfRef register_base(HfMod *mod,const HfEntityDef *def){
 (void)mod;
 assert(def==&base);
 return 1;
}
static HfRef add_variant(HfMod *mod,const HfEntity *def){
 (void)mod;
 static const char *const suffix[]={"/p2"};
 static const HfRef resources[]={2};
 assert(def->own_all && def->base==base.base && def->unit==base.unit && def->title==base.title);
 assert(!strncmp(def->name,base.name,strlen(base.name)));
 assert(!strcmp(def->name+strlen(base.name),suffix[added]));
 return resources[added++];
}
static int set_field(HfMod *mod,HfRef entity,const HfField *field,const HfValue *value){
 (void)mod;
 if(!strcmp(field->component,"MountComponentData")){
  assert(entity==1u || entity==2u);
  assert(value->u64==(mounts%2==0?UINT64_C(0x824B7E0C4C879EB5):UINT64_C(0x08F6089289C83D22)));
  mounts++;
 }else{
  assert(entity==2u && field==&balance[0].field && value==&balance[0].value);
  sets++;
 }
 return 0;
}
static void *record(HfMod *mod,HfRef entity,const char *component,uint32_t layout,uint32_t size){
 (void)mod;(void)layout;(void)size;
 static HfMount mount[EXOLAB_SQUAD_SIZE]={
  {.slot0_attach_node=1,.slot1_attach_node=2},{.slot0_attach_node=1,.slot1_attach_node=2}
 };
 static HfHealth health[EXOLAB_SQUAD_SIZE];
 static HfRotation rotation[EXOLAB_SQUAD_SIZE];
 if(entity==base.base)return NULL;
 assert(entity && entity<=EXOLAB_SQUAD_SIZE);
 if(!strcmp(component,"UnitComponentData"))return &units[entity-1u];
 if(!strcmp(component,"MountComponentData"))return entity==missing_slot?NULL:&mount[entity-1u];
 if(!strcmp(component,"HealthComponentData"))return &health[entity-1u];
 if(!strcmp(component,"RotationComponentData"))return &rotation[entity-1u];
 return NULL;
}
static void log_event(HfMod *mod,const char *fmt,...){(void)mod;(void)fmt;}

int main(void){
 const HfApi api={.size=sizeof api,.add_entity=add_variant,.register_entity=register_base,
                  .set_field=set_field,.record=record,.log=log_event};
 HfMod *mod=(HfMod *)&(const HfApi *){&api};
 assert(frame_register_chassis(mod,&base,(1u<<EXOLAB_ASSAULT_POOL)-1u));
 assert(g_chassis==1 && added==1 && sets==1 && mounts==4);
 assert(frame_matches_chassis(1) && frame_matches_chassis(2) &&
        !frame_matches_chassis(3) && !frame_matches_chassis(4));
 missing_slot=1;
 assert(frame_ready_slots(mod,234)==0x2u && units[0].unit==0 && units[1].unit==234);
 assert(frame_registration_state()==0x102u);
 uint64_t resource=0;
 assert(!strcmp(frame_registration_issue(0,&resource),"Private weapon mount record missing or shared"));
 assert(!frame_registration_issue(1,&resource));
 missing_slot=0;
 assert(frame_ready_slots(mod,345)==0x3u && units[0].unit==345 && units[2].unit==0 && units[3].unit==0);
 assert(!frame_registration_issue(0,&resource));
 return 0;
}
