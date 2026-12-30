#include "core/sdk/hellforge_mod.h"
#include "core/sdk/hellforge_components.h"
#include "core/sdk/hellforge_globals.h"

#include "core/ml_player_deploy.h"

HfRef exolab_scout_variant(unsigned slot);
HfRef exolab_assault_variant(unsigned slot);
const char *exolab_coop_chassis_name(uint64_t resource);
const char *exolab_slot_deployment_text(uint32_t slot,uint32_t kind);

#define EXOLAB_PATRIOT_PACKAGE UINT64_C(0x22749a294788af66)
#define EXOLAB_DEFAULT_ICON "somethinglurks/exolab/icons/deploy"

static const struct ExolabDeployFrame {
 const char *profile_id,*label,*icon;
 HfRef (*variant)(unsigned slot);
 float cooldown;
} exolab_frames[]={
 {"somethinglurks.frame.scout","Scout","somethinglurks/exolab/icons/deploy_scout",exolab_scout_variant,120.f},
 {0}, /* Preserve the numeric Assault ID used by camera and combat systems. */
 {"somethinglurks.frame.assault","Assault","somethinglurks/exolab/icons/deploy_assault",exolab_assault_variant,600.f}
};
enum {
 EXOLAB_FRAME_COUNT=sizeof exolab_frames/sizeof exolab_frames[0],
 EXOLAB_CHASSIS_COUNT=EXOLAB_SQUAD_SIZE*EXOLAB_FRAME_COUNT,
 EXOLAB_POOL_FULL=EXOLAB_FRAME_COUNT+1,
 EXOLAB_PROFILE_PENDING, EXOLAB_ARM_MISSING
};
int exolab_chassis_arms_ready(uint64_t resource);

static uint64_t exolab_payload[EXOLAB_SQUAD_SIZE][2];
static HfRef exolab_albatross,exolab_albatross_turret;
static int exolab_albatross_ready;
static unsigned exolab_albatross_missing=UINT32_MAX;

#define EXOLAB_ALBATROSS_UNIT "somethinglurks/exolab/albatross/unit"
#define EXOLAB_ALBATROSS_FRONT UINT32_C(0xdd495b6e)
#define EXOLAB_ALBATROSS_LEFT UINT32_C(0x030e3db5)
#define EXOLAB_ALBATROSS_REAR UINT32_C(0xf6c56625)

static const HfBehaviour exolab_albatross_full_auto={
 .size=sizeof(HfBehaviour),.base=HF_BEHAVIOUR_PELICAN_TURRET,
 .reserve_rounds=2000,.aim_height=.15f
};
static const HfSet exolab_albatross_gun_stats[]={
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,0),HF_F32(1000.f)},
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,1),HF_F32(1000.f)},
 {HF_FIELD_AT(ProjectileWeapon,fire_rate,2),HF_F32(1000.f)},
 {HF_FIELD(WeaponMagazine,capacity),HF_U32(2000)},
 HF_SET_GROUP(WeaponData,recoil,HF_F32(0)),
 {0}
};
static const HfEntityDef exolab_albatross_gun={
 .size=sizeof(HfEntityDef),.name="somethinglurks/exolab/albatross/turret",
 .base=HF_ENTITY_PELICAN_TURRET,.behaviour=&exolab_albatross_full_auto,
 .own_all=1,.set=exolab_albatross_gun_stats
};
static const HfMountDef exolab_albatross_mounts[]={
 {.slot=0,.entity=&exolab_albatross_gun},
 {.slot=1,.entity=&exolab_albatross_gun},
 {.slot=2,.entity=&exolab_albatross_gun},
 {0}
};
static const HfSet exolab_albatross_hull_stats[]={
 {HF_FIELD(Mount,slot0_attach_node),HF_U32(EXOLAB_ALBATROSS_FRONT)},
 {HF_FIELD(Mount,slot1_attach_node),HF_U32(EXOLAB_ALBATROSS_LEFT)},
 {HF_FIELD(Mount,slot2_attach_node),HF_U32(EXOLAB_ALBATROSS_REAR)},
 {HF_FIELD(Unit,scale_min),HF_F32(1.5f)},
 {0}
};
static const HfEntityDef exolab_albatross_hull={
 .size=sizeof(HfEntityDef),.name="somethinglurks/exolab/albatross/transport",
 .base=HF_ENTITY_PELICAN_TRANSPORT,.unit=EXOLAB_ALBATROSS_UNIT,
 .title="Albatross Heavy Dropship",.mount=exolab_albatross_mounts,
 .own_all=1,.set=exolab_albatross_hull_stats
};

static void exolab_albatross_entities_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;
 (void)user;
 const HfApi *api=HF_API(mod);
 exolab_albatross_ready=0;
 const HfMount *mount=hf_record(mod,exolab_albatross,HfMount);
 const HfUnit *unit=hf_record(mod,exolab_albatross,HfUnit);
 if(!unit || unit==hf_record(mod,HF_ENTITY_PELICAN_TRANSPORT,HfUnit) || unit->unit!=api->resource_hash(EXOLAB_ALBATROSS_UNIT) || unit->scale_min!=1.5f){
  api->log(mod,"EXOLAB ALBATROSS: private unit or scale mismatch; using stock transport");
  return;
 }
 if(!mount || mount==hf_record(mod,HF_ENTITY_PELICAN_TRANSPORT,HfMount) ||
    mount->slot0_entity!=exolab_albatross_turret || mount->slot0_attach_node!=EXOLAB_ALBATROSS_FRONT ||
    mount->slot1_entity!=exolab_albatross_turret || mount->slot1_attach_node!=EXOLAB_ALBATROSS_LEFT ||
    mount->slot2_entity!=exolab_albatross_turret || mount->slot2_attach_node!=EXOLAB_ALBATROSS_REAR){
  api->log(mod,"EXOLAB ALBATROSS: mount mismatch; using stock transport");
  return;
 }
 HfProjectileWeapon *gun=hf_record(mod,exolab_albatross_turret,HfProjectileWeapon);
 const HfProjectileWeapon *stock=hf_record(mod,HF_ENTITY_PELICAN_TURRET,HfProjectileWeapon);
 const HfLoadoutPackage *maelstrom=hf_record(mod,HF_ENTITY_TD110_MAELSTROM,HfLoadoutPackage);
 if(!gun || !stock || gun==stock || !maelstrom || !maelstrom->package){
  api->log(mod,"EXOLAB ALBATROSS: private turret or Maelstrom package unavailable; using stock transport");
  return;
 }
 /* The stock round is absent from the loader's deferred-edit catalogue.
  * Use the same native round and package as the Eagle's Roar arm. */
 api->load_package(mod,maelstrom->package);
 gun->projectile=HF_PROJECTILE_TD110_MAELSTROM_ATTACH_TANK_GUN;
 /* All three Albatross mounts share this private turret record. */
 gun->ejection_effect=gun->casing_effect=gun->link_effect=0;
 gun->casing_audio_event=0;
 for(unsigned i=0;i<3;i++)gun->fire_rate[i]=1000.f;
 exolab_albatross_ready=1;
 api->log(mod,"EXOLAB ALBATROSS: private entity records validated");
}

static HfRef exolab_albatross_transport(HfMod *mod,HfFn_CanGetResource can_get){
 if(!exolab_albatross_ready)return HF_ENTITY_PELICAN_TRANSPORT;
 const HfApi *api=HF_API(mod);
 const uint64_t model=api->resource_hash(EXOLAB_ALBATROSS_UNIT);
 const unsigned missing=
     (!can_get || !can_get(UINT64_C(0xe0a48d0be9a7453f),model)?1u:0u) |
     (!can_get || !can_get(UINT64_C(0x5f7203c8f280dab8),model)?2u:0u) |
     (!can_get || !can_get(UINT64_C(0xa486d4045106165c),model)?4u:0u) |
     (!can_get || !can_get(UINT64_C(0x18dead01056b72e9),HF_ENTITY_PELICAN_TRANSPORT)?8u:0u);
 if(missing!=exolab_albatross_missing){
  exolab_albatross_missing=missing;
  if(missing)api->log(mod,"EXOLAB ALBATROSS: waiting for assets (unit=%u physics=%u animation state=%u bones=%u); using stock transport",
                     !!(missing&1u),!!(missing&2u),!!(missing&4u),!!(missing&8u));
  else api->log(mod,"EXOLAB ALBATROSS: transport assets resident; enabling private delivery");
 }
 return missing?HF_ENTITY_PELICAN_TRANSPORT:exolab_albatross;
}

static uint32_t exolab_types[EXOLAB_SQUAD_SIZE],exolab_selection_cat;
static uint32_t exolab_text_ids[EXOLAB_SQUAD_SIZE][3];
static uint64_t exolab_icon_ids[EXOLAB_FRAME_COUNT+1];
static unsigned exolab_applied_frames[EXOLAB_SQUAD_SIZE];
static unsigned exolab_missing_chassis[EXOLAB_SQUAD_SIZE];
static unsigned exolab_rejected_rows;

unsigned exolab_bound_slot_frame(unsigned slot){
 if(!slot || slot>EXOLAB_SQUAD_SIZE || (exolab_rejected_rows&(1u<<(slot-1u))))return 0;
 return exolab_applied_frames[slot-1u];
}

unsigned exolab_deploy_frame_index(const char *id){
 if(!id)return 0;
 for(unsigned i=0;i<EXOLAB_FRAME_COUNT;i++){
  const char *key=exolab_frames[i].profile_id,*cursor=id;
  if(!key)continue;
  while(*key && *key==*cursor){key++;cursor++;}
  if(*key==*cursor)return i+1u;
 }
 return 0;
}
static uint64_t exolab_pool_chassis(unsigned frame,unsigned variant_index){
 if(!frame || frame>EXOLAB_FRAME_COUNT || !variant_index || variant_index>EXOLAB_SQUAD_SIZE)return 0;
 HfRef (*variant)(unsigned)=exolab_frames[frame-1u].variant;
 return variant?variant(variant_index-1u):0;
}
uint64_t exolab_player_chassis(unsigned frame,unsigned slot){
 return frame && frame==exolab_coop_slot_frame(slot)?exolab_pool_chassis(frame,exolab_coop_slot_variant(slot)):0;
}
unsigned exolab_chassis_frame(uint64_t resource){
 if(resource)for(unsigned frame=1;frame<=EXOLAB_FRAME_COUNT;frame++)
  for(unsigned variant=1;variant<=EXOLAB_SQUAD_SIZE;variant++)
   if(resource==exolab_pool_chassis(frame,variant))return frame;
 return 0;
}
unsigned exolab_chassis_slot(uint64_t resource){
 const unsigned frame=exolab_chassis_frame(resource);
 if(frame)for(unsigned slot=1;slot<=EXOLAB_SQUAD_SIZE;slot++)
  if(resource==exolab_player_chassis(frame,slot))return slot;
 return 0;
}
static HfFn_EngineText exolab_next_engine_text;
static HfFn_StratagemAvailable exolab_next_available;
static unsigned exolab_picker_titles,exolab_picker_checked;
static unsigned exolab_text_hook_attempted;
const char *exolab_frame_label(unsigned frame){
 return frame && frame<=EXOLAB_FRAME_COUNT && exolab_frames[frame-1u].label?
  exolab_frames[frame-1u].label:"Unassigned";
}
enum { EXOLAB_PROMPT_SNAPSHOTS=256, EXOLAB_PROMPT_NAME_BYTES=64 };
typedef struct ExolabPromptText {
 uint32_t id,lookup_seen;
 char name[EXOLAB_PROMPT_NAME_BYTES];
} ExolabPromptText;
static ExolabPromptText exolab_prompt_text[EXOLAB_PROMPT_SNAPSHOTS];
static uint32_t exolab_prompt_count,exolab_prompt_active[EXOLAB_CHASSIS_COUNT];
static uint32_t exolab_frame_title_ids[EXOLAB_CHASSIS_COUNT];
static HfFn_EncyclopediaRecord exolab_encyclopedia;
static float exolab_prompt_retry[EXOLAB_CHASSIS_COUNT];

static void exolab_prompt_tick(HfMod *mod,unsigned index,float dt){
 const HfApi *api=HF_API(mod);
 const unsigned frame=index%EXOLAB_FRAME_COUNT+1u;
 uint32_t *active=&exolab_prompt_active[index];
 float *retry=&exolab_prompt_retry[index];
 const uint64_t resource=exolab_pool_chassis(frame,index/EXOLAB_FRAME_COUNT+1u);
 const uint32_t published=__atomic_load_n(active,__ATOMIC_ACQUIRE);
 if(published && __atomic_load_n(&exolab_prompt_text[published-1u].lookup_seen,__ATOMIC_ACQUIRE)==1u){
  api->log(mod,"EXOLAB INTERACTION: game requested private %s name key=%08x",
           exolab_frame_label(frame),exolab_prompt_text[published-1u].id);
  __atomic_store_n(&exolab_prompt_text[published-1u].lookup_seen,2u,__ATOMIC_RELEASE);
 }
 const char *name=exolab_coop_chassis_name(resource);
 if(!resource || !name || !name[0]){
  __atomic_store_n(active,0u,__ATOMIC_RELEASE);
  return;
 }
 uint32_t id=exolab_frame_title_ids[index];
 if(!id){
  __atomic_store_n(active,0u,__ATOMIC_RELEASE);
  if(dt>0.f && dt<=1.f)*retry-=dt;
  if(*retry>0.f)return;
  *retry=.5f;
  if(!exolab_encyclopedia)exolab_encyclopedia=hf_fn_EncyclopediaRecord(mod);
  if(!exolab_encyclopedia)return;
  const uint8_t *record=exolab_encyclopedia(resource);
  const uint8_t *stock=exolab_encyclopedia(HF_ENTITY_EXO45_PATRIOT_EXOSUIT);
  uint32_t stock_id=0;
  if(!record || !stock || record==stock ||
     api->read((uintptr_t)stock,&stock_id,sizeof stock_id) || !stock_id ||
     api->read((uintptr_t)record,&id,sizeof id) || !id || id==stock_id)return;
  for(unsigned i=0;i<EXOLAB_CHASSIS_COUNT;i++)
   if((i!=index && id==exolab_frame_title_ids[i]))return;
  exolab_frame_title_ids[index]=id;
  api->log(mod,"EXOLAB INTERACTION: private %s title key=%08x",
           exolab_frame_label(frame),id);
 }
 char copy[EXOLAB_PROMPT_NAME_BYTES]={0};
 for(unsigned i=0;i+1<sizeof copy && name[i];i++)copy[i]=name[i];
 /* Text consumers may hold a returned pointer. Keep published text immutable. */
 for(unsigned i=0;i<exolab_prompt_count;i++){
  const ExolabPromptText *snapshot=&exolab_prompt_text[i];
  if(snapshot->id!=id)continue;
  unsigned at=0;
  while(copy[at] && snapshot->name[at]==copy[at])++at;
  if(snapshot->name[at]==copy[at]){
   __atomic_store_n(active,i+1u,__ATOMIC_RELEASE);
   return;
  }
 }
 if(exolab_prompt_count==EXOLAB_PROMPT_SNAPSHOTS){
  __atomic_store_n(active,0u,__ATOMIC_RELEASE);
  return;
 }
 ExolabPromptText *snapshot=&exolab_prompt_text[exolab_prompt_count];
 snapshot->id=id;
 __builtin_memcpy(snapshot->name,copy,sizeof copy);
 __atomic_store_n(active,++exolab_prompt_count,__ATOMIC_RELEASE);
 api->log(mod,"EXOLAB INTERACTION: %s uses profile name %s",exolab_frame_label(frame),copy);
}

static const uint8_t *exolab_engine_text(uint32_t id){
 static const char *const unavailable[]={
  "P1 EXO Deployment Unavailable","P2 EXO Deployment Unavailable",
  "P3 EXO Deployment Unavailable","P4 EXO Deployment Unavailable"
 };
 if(id){
  for(unsigned slot=0;slot<EXOLAB_SQUAD_SIZE;slot++)
   for(unsigned field=0;field<3;field++){
    if(id!=__atomic_load_n(&exolab_text_ids[slot][field],__ATOMIC_ACQUIRE))continue;
    const unsigned missing=__atomic_load_n(&exolab_missing_chassis[slot],__ATOMIC_ACQUIRE);
    if(missing==EXOLAB_POOL_FULL)
     return (const uint8_t *)(field==2?
      "Both Assault chassis are reserved. Select a Scout profile or wait for an Assault reservation to open.":unavailable[slot]);
    if(missing==EXOLAB_ARM_MISSING)
     return (const uint8_t *)(field==2?"An arm is unavailable. Open EXOLab to review the warning and replace it.":unavailable[slot]);
    if(missing==EXOLAB_PROFILE_PENDING)
     return (const uint8_t *)(field==2?"Waiting for the assigned loadout to sync.":unavailable[slot]);
    if(missing)
     return (const uint8_t *)(field==2?
      "The selected EXO chassis could not be registered. Select a different frame in EXOLab.":unavailable[slot]);
    const unsigned label=field==0 && __atomic_load_n(&exolab_picker_titles,__ATOMIC_ACQUIRE)?3u:field;
    const char *value=exolab_slot_deployment_text(slot+1u,label);
    if(value)return (const uint8_t*)value;
   }
  for(unsigned index=0;index<EXOLAB_CHASSIS_COUNT;index++){
   const uint32_t prompt=__atomic_load_n(&exolab_prompt_active[index],__ATOMIC_ACQUIRE);
   if(prompt && prompt<=EXOLAB_PROMPT_SNAPSHOTS && exolab_prompt_text[prompt-1u].id==id){
    ExolabPromptText *snapshot=&exolab_prompt_text[prompt-1u];
    if(!__atomic_load_n(&exolab_picker_titles,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&snapshot->lookup_seen,__ATOMIC_RELAXED)){
     uint32_t unseen=0u;
     __atomic_compare_exchange_n(&snapshot->lookup_seen,&unseen,1u,0,__ATOMIC_RELAXED,__ATOMIC_RELAXED);
    }
    return (const uint8_t*)snapshot->name;
   }
  }
 }
 return exolab_next_engine_text?exolab_next_engine_text(id):NULL;
}

static int exolab_write_checked(const HfApi *api,uintptr_t address,const void *value,size_t size){
 uint8_t verify[8];
 return size<=sizeof verify && !api->write(address,value,size) &&
        !api->read(address,verify,size) && !__builtin_memcmp(verify,value,size);
}
static HfFn_SetStratagemCardEnabled exolab_set_card_next;
static uintptr_t exolab_after_selected;
static uint32_t exolab_picker_keys[EXOLAB_SQUAD_SIZE];
static int exolab_group_hook_attempted;

static void exolab_apply_picker_limit(void *list,uint32_t key,uint8_t enabled,int selected){
 for(unsigned i=0;key && i<EXOLAB_SQUAD_SIZE;i++){
  if(key!=__atomic_load_n(&exolab_picker_keys[i],__ATOMIC_ACQUIRE))continue;
  if(selected){
   /* Native post-pick refresh is replayed for the occupied loadout slots.
    * Extend a selected EXOLab card's exclusion to its three siblings. */
   for(unsigned j=0;j<EXOLAB_SQUAD_SIZE;j++){
    uint32_t other=__atomic_load_n(&exolab_picker_keys[j],__ATOMIC_ACQUIRE);
    if(other && other!=key)exolab_set_card_next(list,other,0);
   }
  }
  if(exolab_local_deploy_slot()!=i+1u || __atomic_load_n(&exolab_missing_chassis[i],__ATOMIC_ACQUIRE)==EXOLAB_ARM_MISSING)enabled=0;
  break;
 }
 exolab_set_card_next(list,key,enabled);
}

static void exolab_set_card_enabled(void *list,uint32_t key,uint8_t enabled){
 int selected=!enabled && (uintptr_t)__builtin_return_address(0)==exolab_after_selected;
 exolab_apply_picker_limit(list,key,enabled,selected);
}

static void exolab_picker_group(HfMod *mod){
 const HfApi *api=HF_API(mod);
 if(!exolab_group_hook_attempted){
  HfFn_SetStratagemCardEnabled fn=hf_fn_SetStratagemCardEnabled(mod);
  if(!fn)return;
  exolab_group_hook_attempted=1;
  uintptr_t after=(uintptr_t)fn+0x5e9u;
  if(api->code_matches && api->code_matches(after-5,"E8 17 FA FF FF 41 FF C7"))
   exolab_after_selected=after;
  if(hf_hook_SetStratagemCardEnabled(mod,exolab_set_card_enabled,&exolab_set_card_next,0))
   api->log(mod,"EXOLAB PICKER: card group hook unavailable");
 }
 static int keys_ready;
 if(!exolab_set_card_next || keys_ready)return;
 HfFn_PickerCatalogueItem item=hf_fn_PickerCatalogueItem(mod);
 HfProgression *account=hf_global_Progression(mod);
 if(!item || !account)return;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  if(!exolab_types[i] || __atomic_load_n(&exolab_picker_keys[i],__ATOMIC_ACQUIRE))continue;
  const uint8_t *record=item(account,exolab_types[i]);
  uint32_t key=0;
  if(record && !api->read((uintptr_t)record+4,&key,sizeof key) && key)
   __atomic_store_n(&exolab_picker_keys[i],key,__ATOMIC_RELEASE);
 }
 keys_ready=1;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++)if(!exolab_picker_keys[i])keys_ready=0;
}
static uint8_t exolab_picker_available(void *account,uint32_t type){
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++)
  if(type==exolab_types[i] && (exolab_local_deploy_slot()!=i+1u || __atomic_load_n(&exolab_missing_chassis[i],__ATOMIC_ACQUIRE)==EXOLAB_ARM_MISSING))return 0;
 return exolab_next_available(account,type);
}

static int exolab_read_card(HfMod *mod,unsigned slot,HfStratagemSettings *row,uint64_t cargo[2]){
 const HfApi *api=HF_API(mod);
 const uintptr_t address=api->stratagem_row(exolab_types[slot]);
 if(!address || api->read(address,row,sizeof *row) || row->type!=exolab_types[slot] ||
    row->delivery!=3 || row->payload_count!=2 || !row->payload ||
    api->read((uintptr_t)row->payload,cargo,2*sizeof *cargo) ||
    (cargo[1]!=HF_ENTITY_PELICAN_TRANSPORT && (!exolab_albatross || cargo[1]!=exolab_albatross)) || (cargo[0] && !exolab_chassis_frame(cargo[0])))return 0;
 for(unsigned i=0;i<=EXOLAB_FRAME_COUNT;i++)if(row->icon==exolab_icon_ids[i])return 1;
 return 0;
}

static int exolab_apply_card(HfMod *mod,unsigned slot,unsigned frame,uint64_t desired,unsigned missing,uint64_t transport){
 const HfApi *api=HF_API(mod);
 const uintptr_t address=api->stratagem_row(exolab_types[slot]);
 HfStratagemSettings row;
 uint64_t cargo[2];
 if(!exolab_read_card(mod,slot,&row,cargo))return 0;
 if(frame>EXOLAB_FRAME_COUNT || (frame && !exolab_frames[frame-1u].variant))frame=0;
 if(frame && (!desired || (cargo[0]!=desired &&
    (!hf_record(mod,desired,HfUnit) || !hf_record(mod,desired,HfMount) ||
     !hf_record(mod,desired,HfHealth) || !hf_record(mod,desired,HfRotation))))){
  if(!missing)missing=frame;
  frame=0;
  desired=0;
 }
 const float cooldown=frame?exolab_frames[frame-1u].cooldown:120.f;
 const uint64_t icon=exolab_icon_ids[frame];
 const uintptr_t payload=(uintptr_t)row.payload;
 if(cargo[1]!=transport &&
    !exolab_write_checked(api,payload+sizeof(uint64_t),&transport,sizeof transport))return 0;
 exolab_payload[slot][1]=transport;

 if(exolab_next_available && (row.traits&(HF_TRAIT_VEHICLE|HF_TRAIT_EXOSUIT))){
  const uint32_t traits=(row.traits&~(HF_TRAIT_VEHICLE|HF_TRAIT_EXOSUIT))|HF_TRAIT_CARGO;
  if(!exolab_write_checked(api,address+offsetof(HfStratagemSettings,traits),&traits,sizeof traits))return 0;
 }
 /* Clear old cargo before updating presentation so a failed rebind cannot
  * deliver the previous frame. */
 const uint64_t empty=0;
 if(cargo[0] && cargo[0]!=desired && !exolab_write_checked(api,payload,&empty,sizeof empty))return 0;
 if(cargo[0]!=desired)exolab_payload[slot][0]=0;
 if(row.icon!=icon && !exolab_write_checked(api,address+offsetof(HfStratagemSettings,icon),&icon,sizeof icon))return 0;
 if(row.cooldown!=cooldown &&
    !exolab_write_checked(api,address+offsetof(HfStratagemSettings,cooldown),&cooldown,sizeof cooldown))return 0;
 if(desired && cargo[0]!=desired && !exolab_write_checked(api,payload,&desired,sizeof desired))return 0;
 exolab_payload[slot][0]=desired;
 if(__atomic_exchange_n(&exolab_missing_chassis[slot],missing,__ATOMIC_ACQ_REL)!=missing && missing){
  if(missing==EXOLAB_POOL_FULL)api->log(mod,"EXOLAB DEPLOY: P%u waiting for an Assault reservation",slot+1u);
  else if(missing==EXOLAB_ARM_MISSING)api->log(mod,"EXOLAB DEPLOY: P%u blocked by unavailable arm",slot+1u);
  else if(missing==EXOLAB_PROFILE_PENDING)api->log(mod,"EXOLAB DEPLOY: P%u waiting for assigned profile sync",slot+1u);
  else api->log(mod,"EXOLAB DEPLOY: P%u %s chassis missing from the entity registry",slot+1u,exolab_frame_label(missing));
 }
 if(exolab_applied_frames[slot]!=frame){
  exolab_applied_frames[slot]=frame;
  api->log(mod,"EXOLAB DEPLOY: P%u bound to %s type=%u cargo=%016llx cooldown=%.0f",
           slot+1u,exolab_frame_label(frame),row.type,(unsigned long long)desired,(double)cooldown);
 }
 __atomic_store_n(&exolab_text_ids[slot][0],row.cased_name_text,__ATOMIC_RELEASE);
 __atomic_store_n(&exolab_text_ids[slot][1],row.name_text,__ATOMIC_RELEASE);
 __atomic_store_n(&exolab_text_ids[slot][2],row.description_text,__ATOMIC_RELEASE);
 return 1;
}

/* Audit engine-owned rows periodically. A changed reservation or newly ready
 * profile always bypasses the interval, including during mission preparation. */
static float exolab_card_audit;
static void exolab_route_cards_elapsed(HfMod *mod,float dt,HfFn_CanGetResource can_get){
 const HfApi *api=HF_API(mod);
 unsigned frames[EXOLAB_SQUAD_SIZE];
 unsigned missing[EXOLAB_SQUAD_SIZE]={0};
 uint64_t wanted[EXOLAB_SQUAD_SIZE];
 int changed=0,safe=1;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  frames[i]=exolab_coop_slot_frame(i+1u);
  wanted[i]=exolab_player_chassis(frames[i],i+1u);
  if(wanted[i] && !exolab_chassis_profile_ready(wanted[i])){
   missing[i]=EXOLAB_PROFILE_PENDING;
   wanted[i]=0;
  }else if(wanted[i] && !exolab_chassis_arms_ready(wanted[i])){
   missing[i]=EXOLAB_ARM_MISSING;
   wanted[i]=0;
  }else if(frames[i]==EXOLAB_ASSAULT_FRAME && !exolab_coop_slot_variant(i+1u))missing[i]=EXOLAB_POOL_FULL;
  if(wanted[i]!=exolab_payload[i][0] || missing[i]!=__atomic_load_n(&exolab_missing_chassis[i],__ATOMIC_ACQUIRE) ||
     (wanted[i] && frames[i]!=exolab_applied_frames[i]))changed=1;
 }
 exolab_card_audit-=dt;
 if(!changed && exolab_card_audit>0.f)return;
 exolab_card_audit=.25f;
 const uint64_t transport=exolab_albatross_transport(mod,can_get);
 /* Release old cargo on every card before binding a chassis to another card. */
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  HfStratagemSettings row;
  uint64_t cargo[2],empty=0;
  if(!exolab_read_card(mod,i,&row,cargo) ||
     (cargo[0] && cargo[0]!=wanted[i] && !exolab_write_checked(api,(uintptr_t)row.payload,&empty,sizeof empty))){
   safe=0;
  }else if(cargo[0]!=wanted[i])exolab_payload[i][0]=0;
 }
 if(!safe){exolab_rejected_rows=(1u<<EXOLAB_SQUAD_SIZE)-1u;return;}
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  if(exolab_apply_card(mod,i,frames[i],wanted[i],missing[i],transport))exolab_rejected_rows&=~(1u<<i);
  else if(!(exolab_rejected_rows&(1u<<i))){
   exolab_rejected_rows|=1u<<i;
   api->log(mod,"EXOLAB DEPLOY: P%u native row not ready or binding refused",i+1u);
  }
 }
}

static void exolab_route_cards(HfMod *mod){exolab_card_audit=0.f;exolab_route_cards_elapsed(mod,0.f,NULL);}

static void exolab_route_tick(HfMod *mod,float dt,void *unused){
 (void)unused;
 const HfApi *api=HF_API(mod);
 const uint32_t state=api->game_state(mod);
 __atomic_store_n(&exolab_picker_titles,state==HF_STATE_SHIP || state==HF_STATE_PREPARE_MISSION,__ATOMIC_RELEASE);
 if(state!=HF_STATE_SHIP && state!=HF_STATE_PREPARE_MISSION && state!=HF_STATE_MISSION){
  exolab_card_audit=0.f;
  for(unsigned i=0;i<EXOLAB_CHASSIS_COUNT;i++)__atomic_store_n(&exolab_prompt_active[i],0u,__ATOMIC_RELEASE);
  return;
 }
 if(!exolab_picker_checked){
  const HfFn_StratagemAvailable available=hf_fn_StratagemAvailable(mod);
  if(available){
   exolab_picker_checked=1;
   if(api->hook(mod,(uintptr_t)available,(void*)exolab_picker_available,(void**)&exolab_next_available))
    api->log(mod,"EXOLAB DEPLOY: independent vehicle selection unavailable");
  }
 }
 exolab_picker_group(mod);
 exolab_route_cards_elapsed(mod,dt,hf_fn_CanGetResource(mod));
 if(!exolab_text_hook_attempted){
  const HfEngineApi *engine=hf_global_EngineApi(mod);
  uintptr_t fn=0;
  if(!engine || !engine->application ||
     api->read((uintptr_t)engine->application+0x3e8,&fn,sizeof fn) || !fn)return;
  exolab_text_hook_attempted=1;
  if(api->hook(mod,fn,(void*)exolab_engine_text,(void**)&exolab_next_engine_text))
   api->log(mod,"EXOLAB DEPLOY: native text hook unavailable");
 }
 if(exolab_next_engine_text)
  for(unsigned i=0;i<EXOLAB_CHASSIS_COUNT;i++)exolab_prompt_tick(mod,i,dt);
}

static void exolab_on_beacon(HfMod *mod,const HfStratagemEvent *ev,void *unused){
 (void)unused;
 if(!ev)return;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++)if(ev->type==exolab_types[i]){
  const unsigned local=exolab_local_deploy_slot();
  HF_API(mod)->log(mod,"EXOLAB DEPLOY: beacon actor=%u card=P%u %s local=P%u type=%u%s",
                   ev->thrower,i+1u,exolab_frame_label(exolab_bound_slot_frame(i+1u)),local,ev->type,
                   local && local!=i+1u?" (other player's card)":"");
  return;
 }
}
uint32_t exolab_deployment_selection_category(void){return exolab_selection_cat;}

int exolab_deploy_init(const HfApi *api,HfMod *mod){
 if(api->register_entity && api->on){
  exolab_albatross=api->register_entity(mod,&exolab_albatross_hull);
  if(exolab_albatross)exolab_albatross_turret=api->register_entity(mod,&exolab_albatross_gun);
  if(exolab_albatross_turret && hf_on_entities_ready(mod,exolab_albatross_entities_ready,NULL))
   api->log(mod,"EXOLAB ALBATROSS: private transport unavailable; using stock transport");
 }

 const HfStratagemCategory cat={.size=sizeof cat,.name="exolab",.title="EXOLab"};
 exolab_selection_cat=api->add_stratagem_category(mod,&cat);
 if(!exolab_selection_cat)return 1;
 static const char *const names[]={
  "somethinglurks/exolab/stratagem/deployment",
  "somethinglurks/exolab/stratagem/deployment_p2",
  "somethinglurks/exolab/stratagem/deployment_p3",
  "somethinglurks/exolab/stratagem/deployment_p4"};
 static const char *const codes[]={"RDLRUDL","RDLRULU","RDLRURU","RDLRUUU"};
 static const char *const titles[]={"P1 EXOLab Deployment","P2 EXOLab Deployment",
                                    "P3 EXOLab Deployment","P4 EXOLab Deployment"};

 exolab_icon_ids[0]=api->resource_hash(EXOLAB_DEFAULT_ICON);
 for(unsigned i=0;i<EXOLAB_FRAME_COUNT;i++)
  exolab_icon_ids[i+1u]=exolab_frames[i].icon?api->resource_hash(exolab_frames[i].icon):exolab_icon_ids[0];
 for(unsigned i=0;i<=EXOLAB_FRAME_COUNT;i++)if(!exolab_icon_ids[i])return 1;
 for(unsigned slot=0;slot<EXOLAB_SQUAD_SIZE;slot++){
  exolab_payload[slot][1]=HF_ENTITY_PELICAN_TRANSPORT;
  static HfEditorEntity mappings[EXOLAB_SQUAD_SIZE][4];
  extern unsigned exolab_editor_arms(unsigned,HfEditorEntity*);
  unsigned used=0;
  HfRef chassis=slot==0?exolab_scout_variant(0):slot==1?exolab_assault_variant(0):0;
  if(chassis && chassis!=HF_ENTITY_EXO45_PATRIOT_EXOSUIT)
   mappings[slot][used++]=(HfEditorEntity){chassis,HF_ENTITY_EXO45_PATRIOT_EXOSUIT};
  used+=exolab_editor_arms(slot,mappings[slot]+used);
  mappings[slot][used]=(HfEditorEntity){0};
  const HfStratagem row={.size=sizeof row,.base=HF_STRATAGEM_EXO45_PATRIOT,
   .editor_like=slot==2?HF_STRATAGEM_EXO55_BREAKTHROUGH_EXOSUIT:
     slot==3?HF_STRATAGEM_EXO49_EMANCIPATOR_EXOSUIT:HF_STRATAGEM_EXO45_PATRIOT,
   .editor_entities=mappings[slot],
   .name=names[slot],.title=titles[slot],.description="Select your active profile in EXOLab, then equip the card marked YOUR EXO.",
   .code=codes[slot],.icon=EXOLAB_DEFAULT_ICON,.payload=exolab_payload[slot],.payload_count=2,
   .flags=HF_TRAIT_CARGO,.package=EXOLAB_PATRIOT_PACKAGE,.cooldown=120.f,.uses=-1,.category=HF_CATEGORY_SUPPLY,
   .selection_category=exolab_selection_cat,.selection_order=slot};
  exolab_types[slot]=api->add_stratagem(mod,&row);
  if(!exolab_types[slot])return 1;
  api->log(mod,"EXOLAB DEPLOY: registered P%u card type=%u",slot+1u,exolab_types[slot]);
 }
 if(hf_on_game_thread(mod,exolab_route_tick,NULL))return 1;
 if(hf_on_stratagem(mod,exolab_on_beacon,NULL,0))
  api->log(mod,"EXOLAB DEPLOY: beacon diagnostics unavailable");
 return 0;
}
