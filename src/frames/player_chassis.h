#ifndef EXOLAB_FRAME_PLAYER_CHASSIS_H
#define EXOLAB_FRAME_PLAYER_CHASSIS_H

#include "../core/ml_player_deploy.h"

static HfRef frame_chassis[EXOLAB_SQUAD_SIZE];
static unsigned frame_verified_slots;
static uint64_t frame_donor;
static uint64_t frame_expected[EXOLAB_SQUAD_SIZE];
static const char *frame_issues[EXOLAB_SQUAD_SIZE];

static void frame_issue(unsigned slot,const char *reason){
 __atomic_store_n(&frame_issues[slot],reason,__ATOMIC_RELEASE);
}
static const char *frame_registration_issue(unsigned slot,uint64_t *resource){
 if(slot>=EXOLAB_SQUAD_SIZE)return NULL;
 *resource=__atomic_load_n(&frame_expected[slot],__ATOMIC_ACQUIRE);
 return __atomic_load_n(&frame_issues[slot],__ATOMIC_ACQUIRE);
}

static unsigned frame_registration_state(void){
 return __atomic_load_n(&frame_verified_slots,__ATOMIC_ACQUIRE);
}

/* Only register the player slots budgeted for this frame. Additional slots
 * follow the same private-record policy as the first copy and use one
 * table 314 row each. The loader controls which components it can copy. */
static int frame_register_chassis(HfMod *mod,const HfEntityDef *base,unsigned player_mask){
 static HfEntity variants[EXOLAB_SQUAD_SIZE-1];
 static char names[EXOLAB_SQUAD_SIZE-1][96];
 static const HfSet fallback_mounts[]={
  {HF_FIELD(Mount,slot0_entity),HF_U64(UINT64_C(0x824B7E0C4C879EB5))},
  {HF_FIELD(Mount,slot1_entity),HF_U64(UINT64_C(0x08F6089289C83D22))}
 };
 const HfApi *api=HF_API(mod);
 unsigned length=0;
 while(base->name[length] && length+4<sizeof names[0])length++;
 if(base->name[length])return 0;
 frame_donor=base->base;
 __atomic_store_n(&frame_expected[0],api->resource_hash?api->resource_hash(base->name):0,__ATOMIC_RELEASE);
 g_chassis=frame_chassis[0]=api->register_entity(mod,base);
 if(!g_chassis)frame_issue(0,"HellForge rejected the chassis registration");

 for(unsigned slot=1;slot<EXOLAB_SQUAD_SIZE;slot++){
  if(!(player_mask&(1u<<slot)))continue;
  char *name=names[slot-1];
  for(unsigned i=0;i<length;i++)name[i]=base->name[i];
  name[length]='/';name[length+1]='p';name[length+2]=(char)('1'+slot);name[length+3]=0;
  HfEntity *variant=&variants[slot-1];
  *variant=(HfEntity){
   .size=sizeof *variant,.base=base->base,.name=name,.unit=base->unit,
   .own_all=base->own_all,.title=base->title,.designation=base->designation,
   .description=base->description
  };
  __atomic_store_n(&frame_expected[slot],api->resource_hash?api->resource_hash(name):0,__ATOMIC_RELEASE);
  const HfRef resource=api->add_entity(mod,variant);
  if(!resource){
   frame_issue(slot,"HellForge rejected the chassis registration");
   api->log(mod,"EXOLAB CHASSIS: rejected registration for %s",name);
   continue;
  }
  int fields_ready=1;
  for(const HfSet *set=base->set;set && set->field.component;set++){
   if(api->set_field(mod,resource,&set->field,&set->value)){
    api->log(mod,"EXOLAB CHASSIS: rejected %s field for %s",set->field.component,name);
    frame_issue(slot,"A required chassis stat edit was rejected");
    fields_ready=0;
    break;
   }
  }
  if(fields_ready)frame_chassis[slot]=resource;
 }
 for(unsigned slot=0;slot<EXOLAB_SQUAD_SIZE;slot++){
  const HfRef resource=frame_chassis[slot];
  if(!resource)continue;
  for(unsigned i=0;i<sizeof fallback_mounts/sizeof fallback_mounts[0];i++)
   if(api->set_field(mod,resource,&fallback_mounts[i].field,&fallback_mounts[i].value)){
    frame_issue(slot,"The default weapon mount edit was rejected");
    frame_chassis[slot]=0;
    api->log(mod,"EXOLAB CHASSIS: default arm setup failed variant=%u",slot+1u);
    break;
   }
 }
 return 1;
}

static unsigned frame_ready_slots(HfMod *mod,uint64_t authored_unit){
 const HfApi *api=HF_API(mod);
 unsigned ready=0;
 for(unsigned slot=0;slot<EXOLAB_SQUAD_SIZE;slot++){
  const HfRef chassis=frame_chassis[slot];
  if(!chassis)continue;
  HfUnit *unit=hf_record(mod,chassis,HfUnit);
  const HfMount *mount=hf_record(mod,chassis,HfMount);
  const HfHealth *health=hf_record(mod,chassis,HfHealth);
  const HfRotation *rotation=hf_record(mod,chassis,HfRotation);
  const char *reason=NULL;
  if(!unit || unit==hf_record(mod,frame_donor,HfUnit))reason="Private chassis model record missing or shared";
  else if(!mount || mount==hf_record(mod,frame_donor,HfMount))reason="Private weapon mount record missing or shared";
  else if(!mount->slot0_attach_node || !mount->slot1_attach_node ||
          mount->slot0_attach_node==mount->slot1_attach_node)reason="The chassis has invalid arm attachment points";
  else if(!health || health==hf_record(mod,frame_donor,HfHealth))reason="Private chassis health record missing or shared";
  else if(!rotation || rotation==hf_record(mod,frame_donor,HfRotation))reason="Private chassis rotation record missing or shared";
  frame_issue(slot,reason);
  if(reason){
   api->log(mod,"EXOLAB CHASSIS: P%u %016llx %s",slot+1u,(unsigned long long)chassis,reason);
   continue;
  }
  unit->unit=authored_unit;
  ready|=1u<<slot;
  api->log(mod,"EXOLAB CHASSIS: P%u %016llx ready, unit=%016llx",slot+1u,
           (unsigned long long)chassis,(unsigned long long)authored_unit);
 }
 __atomic_store_n(&frame_verified_slots,ready|0x100u,__ATOMIC_RELEASE);
 return ready;
}

static int frame_matches_chassis(uint64_t resource){
 if(!resource)return 0;
 for(unsigned slot=0;slot<EXOLAB_SQUAD_SIZE;slot++)
  if(resource==frame_chassis[slot])return 1;
 return 0;
}

#endif
