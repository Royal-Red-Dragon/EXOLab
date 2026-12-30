#ifndef EXOLAB_ML_FLAK_FEED_H
#define EXOLAB_ML_FLAK_FEED_H

#include "ml_flak_reload_rules.h"

static int ml_flak_weapon(uint64_t resource){
 const MlArsenalDef *left=ml_arsenal_find(ML_W_BREAKTHROUGH_FLAK_L);
 const MlArsenalDef *right=ml_arsenal_find(ML_W_BREAKTHROUGH_FLAK_R);
 return resource && ((left && resource==left->entity) || (right && resource==right->entity));
}
static int ml_flak_left(uint64_t resource){
 const MlArsenalDef *left=ml_arsenal_find(ML_W_BREAKTHROUGH_FLAK_L);
 return left && resource==left->entity;
}

static uintptr_t ml_flak_feed_address(HfMod *mod,const void *owner,MlCombatOwner id){
 const HfApi *api=HF_API(mod);
 HfWeaponRoundsManager *manager=hf_global_WeaponRoundsManager(mod);
 uint32_t index,count;
 uintptr_t owners,rows,descriptor;
 if(!manager || api->read((uintptr_t)&manager->count,&count,4) || !count || count>8192 ||
    api->read((uintptr_t)&manager->descriptors,&owners,8) || !owners ||
    api->read((uintptr_t)&manager->live,&rows,8) || !rows)return 0;
 if(exolab_component_index(api,(uintptr_t)manager+0x28,id.entity,&index) && index<count &&
    !api->read(owners+8u*(uintptr_t)index,&descriptor,8) && descriptor==(uintptr_t)owner)
  return rows+20u*(uintptr_t)index;
 /* When the map is unavailable, use the authoritative owner pointers. */
 uintptr_t candidates[32];
 for(uint32_t base=0;base<count;base+=32){
  uint32_t n=count-base<32?count-base:32;
  if(api->read(owners+8u*(uintptr_t)base,candidates,8u*n))return 0;
  for(uint32_t i=0;i<n;i++)if(candidates[i]==(uintptr_t)owner)
   return rows+20u*(uintptr_t)(base+i);
 }
 return 0;
}

static uint32_t ml_flak_capacity(HfMod *mod,const HfWeaponRounds *feed){
 float capacity;
 if(!feed || HF_API(mod)->read((uintptr_t)&feed->feed_capacity_1,&capacity,4) ||
    !(capacity>=1.f && capacity<=2047.f) || (float)(uint32_t)capacity!=capacity)return 0;
 return (uint32_t)capacity;
}
static void ml_flak_feed_sample(HfMod *mod,const void *owner,MlCombatOwner id,
                                const HfWeaponRounds *feed,MlHudArm *arm){
 if(!ml_flak_weapon(id.resource))return;
 arm->feed_capacity=ml_flak_capacity(mod,feed);
 uintptr_t row=ml_flak_feed_address(mod,owner,id);
 uint32_t live[ML_FLAK_FEED_WORDS];
 if(!row || HF_API(mod)->read(row,live,sizeof live))return;
 if(arm->feed_capacity && live[ML_FLAK_LOADED]<=arm->feed_capacity)
  arm->ammo=(MlHudHp){live[ML_FLAK_LOADED],arm->feed_capacity};
 if(live[ML_FLAK_RESERVE]<1000000u){
  arm->spare=live[ML_FLAK_RESERVE];
  arm->reserve_kind=2u;
  arm->reserve_only=0;
 }
}
static uintptr_t ml_flak_live_reload(HfMod *mod,uint32_t weapon,uint32_t live[ML_FLAK_FEED_WORDS],uint32_t *capacity){
 MlCombatOwner id;
 const void *owner=ml_combat_owner(mod,weapon,&id);
 if(!owner || !ml_flak_weapon(id.resource))return 0;
 HfFn_WeaponRoundsRecord record=hf_fn_WeaponRoundsRecord(mod);
 *capacity=ml_flak_capacity(mod,record?record((void*)owner):hf_record(mod,id.resource,HfWeaponRounds));
 uintptr_t row=ml_flak_feed_address(mod,owner,id);
 if(!row || HF_API(mod)->read(row,live,ML_FLAK_FEED_WORDS*sizeof(uint32_t)))return 0;
 return row;
}
static int ml_flak_native_reload_blocked(HfMod *mod,uint32_t weapon){
 MlCombatOwner id;
 if(!ml_combat_owner(mod,weapon,&id) || !ml_flak_weapon(id.resource))return 0;
 if(ml_coop_role==HF_SESSION_SOLO &&
    (!ml_flak_native_diagnostic || ml_flak_left(id.resource)))return 1;
 uint32_t live[ML_FLAK_FEED_WORDS],capacity;
 if(!ml_flak_live_reload(mod,weapon,live,&capacity))return 1;
 const uint32_t loaded=live[ML_FLAK_LOADED],reserve=live[ML_FLAK_RESERVE];
 int allowed=ml_flak_transfer(live,capacity)!=0;
 if(ml_coop_role==HF_SESSION_SOLO)
  HF_API(mod)->log(mod,"EXOLAB FLAK NATIVE: %s entity=%u loaded=%u/%u reserve=%u",
                  allowed?"allow":"block",weapon,loaded,capacity,reserve);
 return !allowed;
}

static uintptr_t ml_flak_reserve_row(HfMod *mod,uint32_t weapon,unsigned *reserve,unsigned *capacity){
 MlCombatOwner id;
 const void *owner=ml_combat_owner(mod,weapon,&id);
 if(!owner || !ml_flak_weapon(id.resource))return 0;
 const HfApi *api=HF_API(mod);
 HfFn_WeaponRoundsRecord get=hf_fn_WeaponRoundsRecord(mod);
 const HfWeaponRounds *record=get?get((void*)owner):NULL;
 if(!record)record=hf_record(mod,id.resource,HfWeaponRounds);
 uintptr_t row=ml_flak_feed_address(mod,owner,id);
 if(!row || !record || api->read((uintptr_t)&record->spare_rounds,capacity,sizeof *capacity) ||
    !*capacity || *capacity>2047 || api->read(row,reserve,sizeof *reserve) || *reserve>2047)return 0;
 return row;
}

int exolab_flak_reserve(HfMod *mod,uint32_t weapon,unsigned *reserve,unsigned *capacity){
 return ml_flak_reserve_row(mod,weapon,reserve,capacity)!=0;
}

int exolab_flak_restock(HfMod *mod,uint32_t weapon,unsigned dose){
 const HfApi *api=HF_API(mod);
 unsigned reserve=0,capacity=0;
 if(!dose || api->is_authority(mod,weapon)!=1 || !api->write_u32_if)return 0;
 uintptr_t row=ml_flak_reserve_row(mod,weapon,&reserve,&capacity);
 if(!row || reserve>=capacity)return 0;
 if(dose>capacity-reserve)dose=capacity-reserve;
 if(api->write_u32_if(mod,row,reserve,reserve+dose))return 0;
 HfFn_EntityToNetwork net=hf_fn_EntityToNetwork(mod);
 HfFn_QueueFieldWrite queue=hf_fn_QueueFieldWrite(mod);
 const uint32_t network=net?net(weapon):0x7fff;
 /* Native rounds-fed reload queues live[0] with this field in build 25480438. */
 if(queue && network<0x7fff)queue(network,0x9a34c336u,(void*)row);
 return (int)dose;
}

static int ml_flak_reload_down;
static struct MlLeftFlakReload {
 uint32_t chassis,weapon,unit,loaded;
 float remaining;
} ml_left_flak_reload;

static void ml_flak_reload_reset(void){
 ml_flak_reload_down=0;
 ml_left_flak_reload=(struct MlLeftFlakReload){0};
}

static void ml_left_flak_begin_shell(HfMod *mod,struct MlLeftFlakReload *reload){
 /* Layer 4 of the private mirrored Flak graph holds its reload clip. */
 const uint64_t animation=UINT64_C(0x358e6810009c595f);
 HfFn_UnitCrossfadeAnimation play=hf_fn_UnitCrossfadeAnimation(mod);
 HfFn_UnitHasAnimationBlender blender=hf_fn_UnitHasAnimationBlender(mod);
 HfFn_CanGetResource available=hf_fn_CanGetResource(mod);
 int has_blender=blender?blender(reload->unit):-1;
 int resident=play && has_blender==1 && available?
  available(UINT64_C(0x931e336d7646cc26),animation):-1;
 int clip=-1;
 if(resident==1)
  clip=play(reload->unit,animation,4,.05f,0,0);
 /* In v0.14.40 the native right reload spent a round every .721 s (median). */
 reload->remaining=.72f;
 HF_API(mod)->log(mod,"EXOLAB FLAK LEFT: shell started entity=%u playback_api=%d blender=%d resident=%d result=%d",
                 reload->weapon,play!=NULL,has_blender,resident,clip);
}

static void ml_left_flak_tick(HfMod *mod,uint32_t chassis,float dt){
 struct MlLeftFlakReload *reload=&ml_left_flak_reload;
 if(!reload->weapon)return;
 const HfApi *api=HF_API(mod);
 MlCombatOwner id;
 uint32_t live[ML_FLAK_FEED_WORDS],capacity;
 uintptr_t row=0;
 if(chassis==reload->chassis && ml_coop_role==HF_SESSION_SOLO &&
    api->is_authority(mod,reload->weapon)==1 && ml_combat_owner(mod,reload->weapon,&id) &&
    id.unit==reload->unit && ml_flak_left(id.resource))
  row=ml_flak_live_reload(mod,reload->weapon,live,&capacity);
 if(!row || live[ML_FLAK_LOADED]!=reload->loaded ||
    !ml_flak_transfer_shell(live,capacity)){
  reload->weapon=0;
  return;
 }
 if(!(dt>0.f && dt<=.3f))return;
 reload->remaining-=dt;
 if(reload->remaining>0.f)return;
 if(api->write(row,live,(ML_FLAK_LOADED+1u)*sizeof(uint32_t))){
  reload->weapon=0;
  return;
 }
 reload->loaded=live[ML_FLAK_LOADED];
 api->log(mod,"EXOLAB FLAK LEFT: shell loaded entity=%u loaded=%u/%u reserve=%u",
          reload->weapon,reload->loaded,capacity,live[ML_FLAK_RESERVE]);
 if(reload->loaded<capacity && live[ML_FLAK_RESERVE])ml_left_flak_begin_shell(mod,reload);
 else reload->weapon=0;
}
typedef void *(__stdcall *MlForegroundWindow)(void);
typedef unsigned long (__stdcall *MlWindowProcess)(void*,unsigned long*);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
static MlForegroundWindow ml_flak_foreground;
static MlWindowProcess ml_flak_window_process;

static void ml_flak_reload_init(void *user32){
 if(!user32)return;
 ml_flak_foreground=(MlForegroundWindow)GetProcAddress(user32,"GetForegroundWindow");
 ml_flak_window_process=(MlWindowProcess)GetProcAddress(user32,"GetWindowThreadProcessId");
}
static void ml_flak_reload_tick(HfMod *mod,uint32_t chassis,int blocked,float dt){
 ml_left_flak_tick(mod,chassis,dt);
 unsigned long pid=0;
 if(ml_flak_foreground && ml_flak_window_process)ml_flak_window_process(ml_flak_foreground(),&pid);
 int down=pid && pid==GetCurrentProcessId() && g_smoke_key_query && ((g_smoke_key_query(0x52)&0x8000) || exolab_pad_key(0x52));
 int edge=down&&!ml_flak_reload_down;
 ml_flak_reload_down=down;
 if(!edge || !chassis || blocked || ml_coop_role!=HF_SESSION_SOLO)return;
 const HfApi *api=HF_API(mod);
 HfMountManager *mounts=hf_global_MountManager(mod);
 uint32_t index,children[2];
 uintptr_t rows=0;
 if(!api->is_authority || !mounts || !exolab_component_index(api,(uintptr_t)mounts+0x20,chassis,&index) ||
    api->read((uintptr_t)&mounts->records,&rows,sizeof rows) || !rows ||
    api->read(rows+24ull*index,children,sizeof children))return;
 for(unsigned i=0;i<2;i++){
  uint32_t weapon=children[i],live[ML_FLAK_FEED_WORDS],capacity;
  if(!weapon || api->is_authority(mod,weapon)!=1)continue;
  uintptr_t row=ml_flak_live_reload(mod,weapon,live,&capacity);
  if(row && ml_flak_left(ml_trace_resource(weapon))){
   MlCombatOwner id;
   if(!ml_left_flak_reload.weapon && ml_flak_transfer_shell(live,capacity) &&
      ml_combat_owner(mod,weapon,&id) && id.unit){
    ml_left_flak_reload=(struct MlLeftFlakReload){.chassis=chassis,.weapon=weapon,.unit=id.unit,
                                                .loaded=live[ML_FLAK_LOADED]-1u};
    ml_left_flak_begin_shell(mod,&ml_left_flak_reload);
   }
   continue;
  }
  if(row && ml_flak_native_diagnostic){
   api->log(mod,"EXOLAB FLAK NATIVE: R pressed entity=%u loaded=%u/%u reserve=%u",
            weapon,live[ML_FLAK_LOADED],capacity,live[ML_FLAK_RESERVE]);
   continue; /* The avatar already sends the right arm its native request. */
  }
  uint32_t amount=row?ml_flak_transfer(live,capacity):0;
  if(!amount)continue;
  /* Commit reserve and loaded count together; preserve the intervening word. */
  if(!api->write(row,live,(ML_FLAK_LOADED+1u)*sizeof(uint32_t)))
   api->log(mod,"EXOLAB FLAK: reload entity=%u transferred=%u loaded=%u reserve=%u",
            weapon,amount,live[ML_FLAK_LOADED],live[ML_FLAK_RESERVE]);
 }
}

#endif
