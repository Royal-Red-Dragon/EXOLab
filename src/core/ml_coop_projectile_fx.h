#ifndef ML_COOP_PROJECTILE_FX_H
#define ML_COOP_PROJECTILE_FX_H

enum {ML_PROJECTILE_FX_CHIN,ML_PROJECTILE_FX_PACIFIER,ML_PROJECTILE_FX_PERIMETER_POOL,ML_PROJECTILE_FX_COUNT};
int exolab_coop_projectile_fx(HfMod *,unsigned,uint32_t,const float[3],const float[3]);

#ifdef ML_COOP_PROJECTILE_FX_IMPLEMENTATION
static uint32_t ml_projectile_fx_type[ML_PROJECTILE_FX_COUNT];
static unsigned ml_projectile_fx_sent[ML_PROJECTILE_FX_COUNT];
static unsigned ml_projectile_fx_received[ML_PROJECTILE_FX_COUNT];
static unsigned ml_projectile_fx_stock_reports[ML_PROJECTILE_FX_COUNT];
static uint32_t ml_pacifier_launch_audio;
uint64_t exolab_chin_mg_resource(void);
int exolab_post_weapon_audio(HfMod *,uint32_t,uint32_t,uint32_t);

static void ml_pacifier_audio_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 const HfRef donor=HF_ENTITY_AM23_EMS_MORTAR_SENTRY;
 const HfProjectileWeapon *gun=hf_record(mod,donor,HfProjectileWeapon);
 if(!gun || !gun->fire_single_audio_event){
  const HfMount *mount=hf_record(mod,donor,HfMount);
  if(mount){
   const HfRef slots[]={mount->slot0_entity,mount->slot1_entity,mount->slot2_entity,
                        mount->slot3_entity,mount->slot4_entity};
   for(unsigned i=0;i<sizeof slots/sizeof *slots;i++){
    gun=slots[i]?hf_record(mod,slots[i],HfProjectileWeapon):NULL;
    if(gun && gun->fire_single_audio_event)break;
   }
  }
 }
 ml_pacifier_launch_audio=gun?gun->fire_single_audio_event:0;
 HF_API(mod)->log(mod,"EXOLAB PACIFIER: donor launch audio event=%08x",ml_pacifier_launch_audio);
}

static int ml_projectile_fx_geometry(const float point[3],const float motion[3],float speed){
 float length=0.f;
 if(!(speed>=.01f && speed<=3000.f))return 0;
 for(unsigned i=0;i<3;i++){
  if(!(point[i]>=-10000.f && point[i]<=10000.f && motion[i]>=-speed*1.002f && motion[i]<=speed*1.002f))
   return 0;
  length+=motion[i]*motion[i];
 }
 return length>.98f*speed*speed && length<1.02f*speed*speed;
}

static void ml_projectile_fx_register(HfMod *mod){
 const HfProjectile chin={.size=sizeof chin,.base=HF_PROJECTILE_MG206_HEAVY_MACHINE_GUN,
                         .name="somethinglurks/exolab/fx/chin_tracer"};
 const HfProjectile ems={.size=sizeof ems,.base=HF_PROJECTILE_AM23_EMS_MORTAR_SENTRY,
                        .name="somethinglurks/exolab/fx/pacifier_shell"};
 const HfProjectile pool={.size=sizeof pool,.base=HF_PROJECTILE_MG206_HEAVY_MACHINE_GUN,
                          .name="somethinglurks/exolab/fx/perimeter_pool"};
 if(!ml_coop_effect_damage)return;
 ml_projectile_fx_type[ML_PROJECTILE_FX_CHIN]=HF_API(mod)->add_projectile(mod,&chin);
 ml_projectile_fx_type[ML_PROJECTILE_FX_PACIFIER]=HF_API(mod)->add_projectile(mod,&ems);
 ml_projectile_fx_type[ML_PROJECTILE_FX_PERIMETER_POOL]=HF_API(mod)->add_projectile(mod,&pool);
}

static int ml_projectile_fx_safe(HfMod *mod,uint32_t type,float *speed){
 const HfApi *api=HF_API(mod);
 HfProjectileSettings row;
 HfDamageInfo damage;
 const HfDamageInfo inert={.id=ml_coop_effect_damage};
 const uintptr_t p=type?api->projectile_row(type):0;
 const uintptr_t d=ml_coop_effect_damage?api->damage_row(ml_coop_effect_damage):0;
 if(!(p && d && !api->read(p,&row,sizeof row) && row.type==type &&
        row.damage==inert.id && !row.impact_explosion && !row.expiry_explosion &&
        !row.ricochets && row.pellet_count==1 && !api->read(d,&damage,sizeof damage) &&
        !__builtin_memcmp(&damage,&inert,sizeof damage)))return 0;
 *speed=row.velocity;
 return 1;
}

static void ml_projectile_fx_ready(HfMod *mod,HfEvent event,void *user){
 (void)event;(void)user;
 const HfApi *api=HF_API(mod);
 for(unsigned i=0;i<ML_PROJECTILE_FX_COUNT;i++){
  uint32_t type=ml_projectile_fx_type[i];
  uintptr_t address=type?api->projectile_row(type):0;
  HfProjectileSettings row;
  if(!address || api->read(address,&row,sizeof row) || row.type!=type)continue;
  row.damage=ml_coop_effect_damage;
  row.impact_explosion=row.expiry_explosion=row.ricochets=0;
  row.pellet_count=1;
  if(i==ML_PROJECTILE_FX_PERIMETER_POOL){
   row.velocity=.02f;
   row.gravity=0.f;
   row.lifetime=12.f;
   row.lifetime_variance=0.f;
   row.spawn_effect=0;
   row.flight_effect=api->resource_hash("content/effects/fac_helldivers/weapon/throwables/molotov_flame");
  }
  if(!api->write(address,&row,sizeof row))
   api->log(mod,"EXOLAB PROJECTILE FX: prepared type=%u speed=%.1f spawn=%016llx flight=%016llx",
            type,(double)row.velocity,(unsigned long long)row.spawn_effect,(unsigned long long)row.flight_effect);
 }
}

/* The engine receives an observer-only projectile type. The original
 * shot/utility remains responsible for damage and for any detonation. */
int exolab_coop_projectile_fx(HfMod *mod,unsigned effect,uint32_t source,
                             const float point[3],const float direction[3]){
 const HfApi *api=HF_API(mod);
 if(ml_coop_role==HF_SESSION_SOLO || effect>=ML_PROJECTILE_FX_COUNT || !api->rpc_send)return 0;
 const uint32_t type=ml_projectile_fx_type[effect];
 HfFn_EntityToNetwork network_of=hf_fn_EntityToNetwork(mod);
 const uint32_t net=network_of?network_of(source):0x7fffu;
 float speed=0.f;
 if(net>=0x7fffu || type>=512u || !ml_projectile_fx_safe(mod,type,&speed))return 0;
 const HfLocalUser *local=hf_global_LocalUser(mod);
 uint64_t peer=0;
 if(!local || api->read((uintptr_t)&local->peer,&peer,sizeof peer) || !peer)return 0;
 if(!ml_projectile_fx_geometry(point,direction,1.f))return 0;
 const HfRpc_add_projectile_to_manager shot={
  .entity=(int32_t)net,.vector3={point[0],point[1],point[2]},
  .vector3_2={direction[0]*speed,direction[1]*speed,direction[2]*speed},.arg3=(int32_t)type,
  .entity_2=(int32_t)net,.entity_3=0x7fff,.peer_id=peer};
 if(!ml_projectile_fx_geometry(shot.vector3,shot.vector3_2,speed))return 0;
 const int rc=hf_rpc_add_projectile_to_manager_send(mod,HF_TO_ALL,&shot);
 if(ml_projectile_fx_sent[effect]++<12u)
  api->log(mod,"EXOLAB PROJECTILE FX: sent type=%u source=%u speed=%.1f result=%d",type,source,(double)speed,rc);
 return rc==0;
}

static int ml_projectile_fx_receive(HfMod *mod,const HfRpcEvent *event,void *unused){
 (void)unused;
 HfRpc_add_projectile_to_manager shot;
 if(hf_rpc_add_projectile_to_manager_read(event,&shot) || shot.arg3<=0)return HF_RPC_KEEP;
 for(unsigned i=0;i<ML_PROJECTILE_FX_COUNT;i++){
  const uint32_t stock=i!=ML_PROJECTILE_FX_PACIFIER?HF_PROJECTILE_MG206_HEAVY_MACHINE_GUN:
                                                  HF_PROJECTILE_AM23_EMS_MORTAR_SENTRY;
  if(i!=ML_PROJECTILE_FX_PERIMETER_POOL && (uint32_t)shot.arg3==stock && ml_projectile_fx_stock_reports[i]++<6u)
   HF_API(mod)->log(mod,"EXOLAB PROJECTILE FX: stock type=%u entity=%d aux=%d/%d motion=%.2f/%.2f/%.2f from_original=%d",
    stock,shot.entity,shot.entity_2,shot.entity_3,(double)shot.vector3_2[0],(double)shot.vector3_2[1],
    (double)shot.vector3_2[2],shot.peer_id==event->sender);
  if((uint32_t)shot.arg3!=ml_projectile_fx_type[i])continue;
  const HfApi *api=HF_API(mod);
  float speed=0.f;
  if(!event->sender || shot.peer_id!=event->sender || shot.entity<0 || shot.entity>=0x7fff ||
     shot.entity_2!=shot.entity || shot.entity_3!=0x7fff || !api->entity_of_network ||
     !ml_projectile_fx_safe(mod,(uint32_t)shot.arg3,&speed) ||
     !ml_projectile_fx_geometry(shot.vector3,shot.vector3_2,speed))return HF_RPC_DROP;
  const uint32_t source=api->entity_of_network(mod,(uint32_t)shot.entity);
  MlTurretEntity identity;
  if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),source,&identity) ||
     identity.network!=(uint32_t)shot.entity)return HF_RPC_DROP;
  if(i==ML_PROJECTILE_FX_CHIN){
   if(identity.resource!=exolab_chin_mg_resource())return HF_RPC_DROP;
  }else if(!ml_coop_from_host(mod,event->sender) || !exolab_chassis_frame(identity.resource)){
   return HF_RPC_DROP;
  }else if(i==ML_PROJECTILE_FX_PACIFIER && ml_pacifier_launch_audio){
   exolab_post_weapon_audio(mod,identity.unit,0,ml_pacifier_launch_audio);
  }
  if(ml_projectile_fx_received[i]++<12u)api->log(mod,
   "EXOLAB PROJECTILE FX: received type=%u net=%u",(unsigned)shot.arg3,(unsigned)shot.entity);
  break;
 }
 return HF_RPC_KEEP;
}
#endif
#endif
