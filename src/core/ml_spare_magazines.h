#ifndef EXOLAB_ML_SPARE_MAGAZINES_H
#define EXOLAB_ML_SPARE_MAGAZINES_H

typedef struct MlSpareMagazine {
 uint32_t entity,unit,remaining,serial,applied;
 int observed_loaded;
 float reload_at;
} MlSpareMagazine;
static MlSpareMagazine ml_spare_magazines[256];
static uint64_t ml_service_shared_keys[384];
static unsigned ml_service_key_count;

static void ml_service_share(HfMod *mod,uint64_t key,const void* value,uint32_t size){
 const HfApi *api=HF_API(mod);
 if(!api->share_set)return;
 for(unsigned i=0;i<ml_service_key_count;i++)if(ml_service_shared_keys[i]==key){
  api->share_set(mod,key,value,size);return;
 }
 if(ml_service_key_count<sizeof ml_service_shared_keys/sizeof *ml_service_shared_keys &&
    !api->share_set(mod,key,value,size))ml_service_shared_keys[ml_service_key_count++]=key;
}
static void ml_spare_reset(void){
 __builtin_memset(ml_spare_magazines,0,sizeof ml_spare_magazines);
}

static unsigned ml_spare_allowance(const MlProfile *profile,uint32_t frame){
 unsigned allowance=frame==3u;
 int index=profile?ui_frame_lookup(profile->frame_id):-1;
 if(index<0)return allowance;
 for(int i=0;i<g_frames[index].slots;i++)
  if(ml_equal(g_frames[index].slot[i].id,"utility.2") &&
     ml_equal(profile->item_ids[i],ML_U_PACKHORSE))return allowance+1;
 return allowance;
}
static int ml_spare_compatible(uint64_t resource){
 for(int i=0;i<MLA_COUNT;i++)
  if(ml_arsenal[i].ready && ml_arsenal[i].entity==resource)
   return (ml_arsenal[i].ammo_type==MLA_MAGAZINE && !ml_is_plasma_repeater(&ml_arsenal[i])) ||
          ml_arsenal[i].ammo_type==MLA_MICRO_ROCKET_FEED;
 for(int i=0;i<ml_external_count;i++)
  if(ml_external[i].ready && ml_external[i].entity==resource)
   return ml_external[i].kind==ML_W_FEED_MAGAZINE;
 return 0;
}
typedef struct {
 uint64_t resource;
 uint32_t remaining,seconds,fill_serial;
} MlSpareShared;

static uint64_t ml_spare_key(uint32_t hull,unsigned side){
 return UINT64_C(0x4558535000000000)|((uint64_t)hull<<1)|side;
}

static int ml_spare_insert(HfMod *mod,uint32_t weapon,MlHudArm *arm){
 HfWeaponManager *weapons=hf_global_WeaponManager(mod);
 if(!arm->ammo.maximum || !weapons || HF_API(mod)->is_authority(mod,weapon)!=1 ||
    ml_foundry_rounds(weapons,weapon)!=0)return 0;
 ml_foundry_add(NULL,weapon,(int32_t)arm->ammo.maximum);
 int32_t after=ml_foundry_rounds(weapons,weapon);
 if(after<=0 || (uint32_t)after>arm->ammo.maximum)return 0;
 arm->ammo.current=(uint32_t)after;
 return 1;
}

static void ml_spare_sample(HfMod *mod,uint32_t hull,unsigned side,uint32_t weapon,MlHudArm *arm,unsigned allowance){
 if(!weapon || !allowance || arm->lost ||
    !arm->present || (!arm->ammo.maximum && ml_coop_role!=HF_SESSION_JOINER) ||
    !ml_foundry_add || !ml_foundry_rounds)return;
 const HfApi *api=HF_API(mod);
 MlTurretEntity id;
 if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),weapon,&id) || !ml_spare_compatible(id.resource))return;
 MlTurretEntity owner;
 const uint32_t network=ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),hull,&owner)?owner.network:0x7fff;
 const uint64_t key=ml_spare_key(network,side);
 MlSpareMagazine *state=NULL,*vacant=NULL;
 for(unsigned i=0;i<256;i++){
  MlSpareMagazine *s=&ml_spare_magazines[i];
  if(s->entity==weapon && s->unit==id.unit){state=s;break;}
  if(!s->entity && !vacant)vacant=s;
 }
 if(!state){
  if(!vacant)return;
  *vacant=(MlSpareMagazine){.entity=weapon,.unit=id.unit,.remaining=allowance};
  state=vacant;
 }
 if(ml_coop_role==HF_SESSION_JOINER){
  MlSpareShared row;
  if(!api->share_get || network>=0x7fff ||
     api->share_get(mod,key,&row,sizeof row)!=sizeof row || row.resource!=id.resource ||
     row.remaining>allowance || row.seconds>10)return;
  if(row.fill_serial && row.fill_serial!=state->applied && ml_spare_insert(mod,weapon,arm))
   state->applied=row.fill_serial;
  arm->reload_seconds=row.seconds;
  arm->spare+=row.remaining;
 }else{
  if(arm->ammo.current){
   state->observed_loaded=1;
   state->reload_at=0.f;
  }else if(state->observed_loaded && state->remaining && !state->reload_at){
   state->remaining--;
   state->serial++;
   state->reload_at=ml_coop_clock+10.f;
  }
  uint32_t fill=0;
  if(state->reload_at>0.f){
   if(ml_coop_clock<state->reload_at)
    arm->reload_seconds=(uint32_t)(state->reload_at-ml_coop_clock+.999f);
   else if(ml_spare_insert(mod,weapon,arm))state->reload_at=0.f;
   else{arm->reload_seconds=1;fill=state->serial;}
  }
  arm->spare+=state->remaining;
  if(ml_coop_role==HF_SESSION_HOST && network<0x7fff && api->share_set && api->share_get){
   const MlSpareShared row={id.resource,state->remaining,arm->reload_seconds,fill};
   MlSpareShared prior;
   if(api->share_get(mod,key,&prior,sizeof prior)!=sizeof prior ||
      __builtin_memcmp(&prior,&row,sizeof row))ml_service_share(mod,key,&row,sizeof row);
  }
 }
 arm->reserve_kind=1u;
 arm->reserve_only=0;
}

static void ml_spare_service_tick(HfMod *mod,uint32_t state,float dt){
 static float wait;
 if(state==HF_STATE_SHIP && ml_service_key_count){
  const HfApi *api=HF_API(mod);
  if(ml_coop_role==HF_SESSION_HOST && api->share_set)
   for(unsigned i=0;i<ml_service_key_count;i++)api->share_set(mod,ml_service_shared_keys[i],NULL,0);
  ml_service_key_count=0;
 }
 if(state!=HF_STATE_MISSION || ml_coop_role==HF_SESSION_SOLO){wait=0.f;return;}
 wait-=dt;
 if(wait>0.f || !ml_foundry_capacity || !ml_foundry_rounds)return;
 wait=.15f;
 HfWeaponManager *weapons=hf_global_WeaponManager(mod);
 if(!weapons)return;
 for(unsigned i=0;i<64;i++){
  const MlTurretChassis *chassis=&ml_turret_chassis[i];
  uint32_t guns[5];
  if(!chassis->entity || !ml_turret_mount_children(mod,chassis->entity,guns))continue;
  const MlProfile *profile=ml_coop_chassis_profile(chassis->resource);
  const unsigned allowance=ml_spare_allowance(profile,exolab_chassis_frame(chassis->resource));
  if(!allowance)continue;
  for(unsigned j=0;j<2;j++){
   if(!guns[j] || guns[j]==UINT32_MAX)continue;
   int maximum=ml_foundry_capacity(NULL,guns[j]),current=ml_foundry_rounds(weapons,guns[j]);
   if(current<0){
    const HfApi *api=HF_API(mod);
    HfWeaponMagazines *magazines=hf_global_WeaponMagazines(mod);
    uint32_t index;
    uintptr_t live=0,owners=0,owner=0;
    HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
    if(magazines && describe && exolab_component_index(api,(uintptr_t)magazines+0x20,guns[j],&index) &&
       !api->read((uintptr_t)&magazines->descriptors,&owners,8) && owners &&
       !api->read(owners+8ull*index,&owner,8) && owner && owner==(uintptr_t)describe(guns[j]) &&
       !api->read((uintptr_t)&magazines->live,&live,8) && live)
     api->read(live+12ull*index+4,&current,sizeof current);
   }
   if(maximum<=0 || current<0)continue;
   MlHudArm view={.present=1};
   view.ammo.maximum=(uint32_t)maximum;view.ammo.current=(uint32_t)current;
   ml_spare_sample(mod,chassis->entity,j,guns[j],&view,allowance);
  }
 }
}
#endif
