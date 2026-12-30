#ifndef EXOLAB_ML_EQUIPMENT_VISUALS_H
#define EXOLAB_ML_EQUIPMENT_VISUALS_H

extern uint32_t exolab_rig_attach(HfMod*,uint32_t,uint32_t,uint64_t);
extern int exolab_rig_live(HfMod*,uint32_t,uint64_t);
extern void exolab_rig_detach(HfMod*,uint32_t,uint64_t);

#include "ml_doghouse_trial.h"
enum { ML_VISUAL_SPREAD=3, ML_VISUAL_BULWARK=4, ML_VISUAL_COUNT=5 };

typedef struct MlEquipmentVisual {
 uint64_t chassis;
 uint32_t entity,unit,child[ML_VISUAL_COUNT];
 uint64_t model[ML_VISUAL_COUNT];
 float occupied_seconds,stable_seconds,missing_seconds;
 int stock_visible,utilities_settled,shield_reported,shield_missing_reported;
 unsigned announced;
} MlEquipmentVisual;

static MlEquipmentVisual ml_visuals[24];
static uintptr_t ml_visibility_global;
static float ml_visual_poll;
static const char ml_visual_model_root[]="somethinglurks/exolab/utility_models/";

static void ml_equipment_visual_init(HfMod *mod){
 const HfApi *api=HF_API(mod);
 size_t size;
 uintptr_t base=api->module_base("game.dll",&size);
 const uintptr_t witness=0x721efc;
 int32_t displacement;
 if(!base || size<witness+74 || !ml_equal(api->build_id(),"25480438") ||
    !api->code_matches ||
    !api->code_matches(base+witness,"48 8B 35 ?? ?? ?? ?? 4D 8B F8 44 0F B6 6C 24 70 8B DA 41 BC 04 00 00 00") ||
    !api->code_matches(base+0x7216c0,"49 8B 45 30 8B D5 48 8B 3C D0 44 39 67 0C") ||
    !ml_launcher_read(api,base+witness+3,&displacement,4))return;
 intptr_t offset=(intptr_t)witness+7+displacement;
 if(offset>=0 && (size_t)offset<=size-sizeof(uintptr_t)){
  ml_visibility_global=base+(uintptr_t)offset;
  api->log(mod,"EXOLAB LAUNCHER: built-in geometry visibility layout recognized");
 }
}

/* The native launcher uses visibility group 14. Group 15 is its companion
 * mask bit. Notify the game through the same dirty mask the stock path uses. */
static int ml_equipment_show_launcher(HfMod *mod,const MlEquipmentVisual *v){
 const HfApi *api=HF_API(mod);
 uintptr_t manager=ml_visibility_global?ml_launcher_pointer(api,ml_visibility_global):0;
 HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
 uintptr_t owner=describe?(uintptr_t)describe(v->entity):0;
 uint32_t index,count;
 if(!manager || !owner || !ml_launcher_index(api,manager+0x18,v->entity,&index) ||
    !ml_launcher_read(api,manager+0xc,&count,4) || index>=count)return 0;
 uintptr_t owners=ml_launcher_pointer(api,manager+0x30);
 uintptr_t rows=ml_launcher_pointer(api,manager+0x38);
 if(!owners || !rows || ml_launcher_pointer(api,owners+8u*index)!=owner)return 0;
 uintptr_t row=rows+24u*index;
 uint32_t applied,current[4];
 if(!ml_launcher_read(api,row,&applied,4) ||
    !ml_launcher_read(api,row+8,current,sizeof current))return 0;
 const uint32_t mask=0xc000u, visible=0x8000u;
 if((applied&mask)==visible && (current[0]&mask)==visible)return 1;
 current[0]=(current[0]&~mask)|visible;
 current[2]|=mask;
 return api->write(row+8,current,sizeof current)==0;
}

static void ml_equipment_visual_clear(HfMod *mod,MlEquipmentVisual *v){
 for(unsigned slot=0;slot<ML_VISUAL_COUNT;slot++)
  if(v->child[slot])exolab_rig_detach(mod,v->child[slot],v->model[slot]);
 *v=(MlEquipmentVisual){0};
}
static void ml_equipment_visual_reset(HfMod *mod){
 for(unsigned i=0;i<24;i++)ml_equipment_visual_clear(mod,&ml_visuals[i]);
 ml_visual_poll=0.f;
}
static void ml_equipment_visual_spawn(HfMod *mod,const HfSpawnEvent *e,void *unused){
 (void)mod;(void)unused;
 if(!e || !e->entity || !ml_coop_chassis_frame(e->resource))return;
 MlEquipmentVisual *free_slot=NULL;
 for(unsigned i=0;i<24;i++){
  if(ml_visuals[i].entity==e->entity)return;
  if(!ml_visuals[i].entity && !free_slot)free_slot=&ml_visuals[i];
 }
 if(free_slot)*free_slot=(MlEquipmentVisual){.chassis=e->resource,.entity=e->entity};
}
static void ml_equipment_visual_destroyed(HfMod *mod,const HfKillEvent *e,void *unused){
 (void)unused;
 if(!e || !e->victim)return;
 for(unsigned i=0;i<24;i++)
  if(ml_visuals[i].entity==e->victim)ml_equipment_visual_clear(mod,&ml_visuals[i]);
}
static void ml_equipment_visual_tick(HfMod *mod,float dt,uint32_t pilot,uint32_t pilot_unit){
 const HfApi *api=HF_API(mod);
 ml_visual_poll+=dt;
 if(ml_visual_poll<.25f)return;
 const float elapsed=ml_visual_poll;
 ml_visual_poll=0.f;
 for(unsigned i=0;i<24;i++){
  MlEquipmentVisual *v=&ml_visuals[i];
  if(!v->chassis)continue;
  const MlProfile *profile=ml_coop_chassis_profile(v->chassis);
  if(!profile)continue;
  uint32_t unit=0;
  if(!exolab_lookup_entity_unit(mod,v->entity,v->chassis,&unit)){
   v->missing_seconds+=elapsed;
   if(v->unit && v->missing_seconds>=3.f)ml_equipment_visual_clear(mod,v);
   continue;
  }
  v->missing_seconds=0.f;
  if(v->unit && v->unit!=unit){
   uint64_t chassis=v->chassis;
   uint32_t entity=v->entity;
   ml_equipment_visual_clear(mod,v);
   v->chassis=chassis;v->entity=entity;
  }
  v->unit=unit;
  if(ml_coop_role!=HF_SESSION_SOLO){
   MlTurretEntity hull;
   if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),v->entity,&hull) ||
      hull.unit!=unit || hull.resource!=v->chassis || hull.network>=0x7fffu){
    v->stable_seconds=0.f;
    continue;
   }
   if(v->stable_seconds<1.f){
    v->stable_seconds+=elapsed;
    continue;
   }
  }
  if(!v->utilities_settled){
   if(pilot==v->entity && pilot_unit==unit)v->occupied_seconds+=elapsed;
   else v->occupied_seconds=0.f;
   v->utilities_settled=v->occupied_seconds>=.75f;
  }
  const char *parts[ML_VISUAL_COUNT]={0};
  uint32_t sockets[]={ML_SOCKET_RIGHT,ML_SOCKET_LEFT,ML_SOCKET_PELVIS,ML_SOCKET_TOP,ML_SOCKET_TOP};
  int launcher=0,support_smoke=0,fumigator=0,doghouse=0;
  int frame=ui_frame_lookup(profile->frame_id);
  if(frame<0)continue;
  for(int k=0;k<g_frames[frame].slots;k++){
   const char *slot=g_frames[frame].slot[k].id,*id=profile->item_ids[k];
   if(ml_equal(slot,"utility.1")){
    launcher=ml_equal(id,ML_EXO_STRATAGEM_UTILITY_ID);
    fumigator=ml_equal(id,ML_U_FUMIGATOR)||ml_equal(id,ML_U_INCENDIARY);
    support_smoke=ml_equal(id,ML_SMOKE_UTILITY_ID);
    if(fumigator || support_smoke)parts[ML_VISUAL_SPREAD]="utility_generic_spread_launchers";
    if(support_smoke)sockets[ML_VISUAL_SPREAD]=ML_SOCKET_RIGHT;
    if(ml_equal(id,ML_U_PACIFIER))parts[0]="utility_launcher";
   }else if(ml_equal(slot,"utility.2")){
    if(ml_equal(id,ML_U_RELAY_SHIELD) && !v->shield_reported){
     uint32_t children[5]={0};
     MlTurretEntity relay={0};
     if(ml_turret_mount_children(mod,v->entity,children) &&
        ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),children[4],&relay) &&
        relay.resource==HF_ENTITY_FX12_SHIELD_GENERATOR_RELAY){
      HfShieldManager *manager=hf_global_ShieldManager(mod);
      uint32_t index;
      if(manager && exolab_component_index(api,(uintptr_t)&manager->map,relay.entity,&index)){
       v->shield_reported=1;
       api->log(mod,"EXOLAB FX-12: verified shield component on relay child=%u chassis=%u network=%u",
                relay.entity,v->entity,relay.network);
      }
     }
     if(!v->shield_reported && !v->shield_missing_reported && v->utilities_settled){
      v->shield_missing_reported=1;
      api->log(mod,"EXOLAB FX-12: no live shield binding after boarding chassis=%u slot4=%u resource=%016llx",
               v->entity,children[4],(unsigned long long)relay.resource);
     }
    }
    doghouse=ml_equal(id,ML_U_DOGHOUSE);
    if(ml_equal(id,ML_U_SEER))parts[1]="utility_seer";
    if(ml_equal(id,ML_U_WATCHMAN))parts[1]="utility_huntsman";
    if(ml_equal(id,ML_U_PACKHORSE))parts[1]="utility_packhorse";
    if(ml_equal(id,ML_U_ARCTIC))parts[1]="utility_arctic";
    if(ml_equal(id,ML_U_BULWARK))parts[ML_VISUAL_BULWARK]="utility_bulwark";
    if(ml_equal(id,ML_SMOKE_UTILITY_ID))parts[ML_VISUAL_SPREAD]="utility_generic_spread_launchers";
    if(ml_equal(id,"somethinglurks.utility.super-destroyer-guidance-uplink"))parts[1]="utility_uplink";
   }else if(ml_equal(id,"somethinglurks.passive.expanded-fuel-tanks"))parts[2]="utility_fuel_tank";
  }
  if(doghouse && ml_doghouse.model && !(v->announced&(1u<<1))){
   /* The wearable unit has a drop actor. Use the private GLB's render unit. */
   const uint64_t package=api->resource_hash("somethinglurks/exolab/doghouse_assets");
   const int loaded=api->load_package(mod,package);
   if(loaded!=HF_PACKAGE_LOADING){
    v->announced|=1u<<1;
    v->model[1]=api->resource_hash("somethinglurks/exolab/doghouse_backpack");
    if(loaded==HF_PACKAGE_RESIDENT)
     v->child[1]=exolab_rig_attach(mod,unit,ML_SOCKET_LEFT,v->model[1]);
    api->log(mod,"EXOLAB DOGHOUSE: cosmetic shoulder preview chassis=%u child=%u package=%d",
             v->entity,v->child[1],loaded);
   }
  }
  if(launcher && ml_equipment_show_launcher(mod,v) && !v->stock_visible){
   v->stock_visible=1;
   api->log(mod,"EXOLAB LAUNCHER: built-in geometry enabled mech=%u",v->entity);
  }
  if(support_smoke && !v->child[ML_VISUAL_SPREAD])parts[0]="utility_launcher";
  int attached_new=0;
  for(unsigned slot=0;slot<ML_VISUAL_COUNT;slot++){
   if(!parts[slot])continue;
   const int new_utility=slot==ML_VISUAL_BULWARK || ml_equal(parts[slot],"utility_arctic");
   const int packhorse=ml_equal(parts[slot],"utility_packhorse");
   const int rigid=new_utility || slot==ML_VISUAL_SPREAD || packhorse;
   const char *package=new_utility?"somethinglurks/exolab/bulwark_arctic":
                       slot==ML_VISUAL_SPREAD?"somethinglurks/exolab/spread_utility":
                                              "somethinglurks/exolab/packhorse_utility";
   if(v->child[slot] && exolab_rig_live(mod,v->child[slot],v->model[slot]))continue;
   if(rigid && ((!packhorse && !(slot==ML_VISUAL_SPREAD && (fumigator || support_smoke)) && !v->utilities_settled) || attached_new ||
      api->load_package(mod,api->resource_hash(package))!=HF_PACKAGE_RESIDENT))continue;
   if(!v->model[slot]){
    char path[96];
    ml_copy(path,sizeof path,rigid?package:ml_visual_model_root);
    if(rigid)ml_cat(path,sizeof path,"/");
    ml_cat(path,sizeof path,parts[slot]);
    v->model[slot]=api->resource_hash(path);
   }
   if(rigid && !(v->announced&(1u<<slot))){
    v->announced|=1u<<slot;
    api->log(mod,"EXOLAB UTILITY MODEL: attaching %s mech=%u",parts[slot],v->entity);
   }
   v->child[slot]=exolab_rig_attach(mod,unit,sockets[slot],v->model[slot]);
   if(rigid && v->child[slot]){
    attached_new=1;
    if(slot==ML_VISUAL_SPREAD && support_smoke && v->child[0]){
     exolab_rig_detach(mod,v->child[0],v->model[0]);
     v->child[0]=0;
    }
   }
   if(v->child[slot])api->log(mod,"EXOLAB UTILITY MODEL: attached %s mech=%u",parts[slot],v->entity);
  }
 }
}
static uint32_t ml_equipment_support_model(uint32_t entity,uint32_t unit){
 for(unsigned i=0;i<24;i++)
  if(ml_visuals[i].entity==entity && ml_visuals[i].unit==unit)return ml_visuals[i].child[0];
 return 0;
}
static uint32_t ml_equipment_spread_model(HfMod *mod,uint32_t entity,uint32_t unit){
 for(unsigned i=0;i<24;i++){
  const MlEquipmentVisual *v=&ml_visuals[i];
  if(v->entity==entity && v->unit==unit &&
     exolab_rig_live(mod,v->child[ML_VISUAL_SPREAD],v->model[ML_VISUAL_SPREAD]))
   return v->child[ML_VISUAL_SPREAD];
 }
 return 0;
}
#endif

