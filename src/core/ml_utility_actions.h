#ifndef EXOLAB_ML_UTILITY_ACTIONS_H
#define EXOLAB_ML_UTILITY_ACTIONS_H

int exolab_utility_repulse(HfMod*,uint32_t,const float[3]);
void exolab_utility_camera_use(int enabled);
unsigned exolab_seer_scan(HfMod*,uint32_t,uint32_t,uint32_t[10]);
int exolab_utility_aim(HfMod*,uint32_t,float[3],float[3]);
static HfFn_AddHealthFraction ml_utility_heal;
static uint32_t ml_support_down,ml_shepherd_down;
static void ml_utility_actions_load(HfMod *mod){ml_utility_heal=hf_fn_AddHealthFraction(mod);}
typedef struct MlUtilityUnit {
 uint32_t entity,unit,support,charges,maximum,burst,last_hp,repair_ticks;
 uint64_t remote_peer;
 uint32_t remote_network;
 int caretaker,shepherd,seer,ems_pending;
 float ems_position[3],ems_direction[3];
 float seer_delay,unavailable;
 float cooldown,delay,age,quiet,repair_timer,shepherd_cooldown;
 float shepherd_retry,shepherd_pending;
 float coolant_time,shepherd_direction[3];
 int shepherd_launch,coolant_active;
 float origin[3],forward[2],spread_points[4][3];
 int model_pattern,spread_spent;
} MlUtilityUnit;
static MlUtilityUnit ml_utility_units[96];
static MlUtilityUnit *ml_last_support_unit;

static int ml_support_type(const MlProfile *p){
 for(int f=0;f<g_frame_count;f++)if(ml_equal(p->frame_id,g_frames[f].id)){
  for(int k=0;k<g_frames[f].slots;k++)if(ml_equal(g_frames[f].slot[k].id,"utility.1")){
   const char *id=p->item_ids[k];
   if(ml_equal(id,ML_U_REPULSOR))return 1;
   if(ml_equal(id,ML_U_FUMIGATOR))return 2;
   if(ml_equal(id,ML_U_INCENDIARY))return ML_SUPPORT_INCENDIARY;
   if(ml_equal(id,ML_U_QUENCH))return 3;
   if(ml_equal(id,ML_U_PACIFIER))return 4;
   if(ml_equal(id,ML_U_COOLANT))return 6;
  }
  break;
 }
 return 0;
}
static MlUtilityUnit *ml_utility_bind(HfMod *mod,const MlSnapshot *snap){
 MlUtilityUnit *vacant=0;
 for(unsigned i=0;i<sizeof ml_utility_units/sizeof ml_utility_units[0];i++){
  MlUtilityUnit *s=&ml_utility_units[i];
  if(s->entity==snap->entity && s->unit==snap->unit)return s;
  if(!s->entity && !vacant)vacant=s;
 }
 if(!vacant)return 0;
 MlTurretEntity chassis;
 if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),snap->entity,&chassis) || chassis.unit!=snap->unit)return 0;
 const MlProfile *p=ml_coop_chassis_profile(chassis.resource);
 if(!p)return 0;
 vacant->entity=snap->entity;vacant->unit=snap->unit;
 vacant->support=ml_support_type(p);
 const uint32_t base=vacant->support==6?100u:(vacant->support==2 || vacant->support==4 || vacant->support==ML_SUPPORT_INCENDIARY)?20u:0u;
 if(base)vacant->charges=vacant->maximum=ml_utility_reserve(base,ml_native_profile_passives(p).utility_ammo_mul);
 for(int f=0;f<g_frame_count;f++)if(ml_equal(p->frame_id,g_frames[f].id)){
  for(int k=0;k<g_frames[f].slots;k++)if(ml_equal(g_frames[f].slot[k].id,"utility.2")){
   vacant->seer=ml_equal(p->item_ids[k],ML_U_SEER);
   vacant->caretaker=ml_equal(p->item_ids[k],ML_U_CARETAKER);
   vacant->shepherd=ml_equal(p->item_ids[k],ML_U_SHEPHERD);
  }
  break;
 }
 return vacant;
}
/* All effect-only utilities use the same socket lookup. If a model is added,
   its parent should be this same hash. Soldier can use the stock arm/center
   joints until it has the EXOLab utility sockets. */
static int ml_utility_origin(HfMod *mod,uint32_t unit,uint32_t socket,float out[3]){
 if(ml_utility_node_position(mod,unit,socket,out))return 1;
 if(socket==ML_SOCKET_RIGHT && ml_smoke_read_node(mod,unit,83,out))return 1;
 if(socket==ML_SOCKET_LEFT && ml_smoke_read_node(mod,unit,84,out))return 1;
 if(socket==ML_SOCKET_TOP){
  float left[3],right[3];
  if(ml_smoke_read_node(mod,unit,84,left)&&ml_smoke_read_node(mod,unit,83,right)){
   for(int i=0;i<3;i++)out[i]=(left[i]+right[i])*.5f;
   out[2]+=.45f;return 1;
  }
 }
 return ml_smoke_read_node(mod,unit,0,out);
}
static int ml_utility_health(HfMod *mod,uint32_t entity,HfHealthManager **out,int *hp,int *max){
 const HfApi *api=HF_API(mod);
 HfHealthManager *manager=hf_global_HealthManager(mod);
 if(!manager || !ml_passive_owned_entity(mod,entity))return 0;
 uint32_t index,count,life;
 uintptr_t records,ext;
 if(!exolab_component_index(api,(uintptr_t)manager+0x1030,entity,&index) ||
    api->read((uintptr_t)&manager->count,&count,4) || index>=count ||
    api->read((uintptr_t)&manager->records,&records,sizeof records) || !records ||
    api->read((uintptr_t)&manager->ext,&ext,sizeof ext) || !ext)return 0;
 uintptr_t row=records+0x1b8ull*index;
 if(api->read(row+0x19c,&life,4) || life || api->read(row+0x14,hp,4) ||
    api->read(ext+0x1cull*index+0x14,max,4) || *hp<=0 || *max<*hp || *max>1000000)return 0;
 *out=manager;return 1;
}
static int ml_utility_accepted(int status){
 return status==HF_ACT_DONE || status==HF_ACT_REQUESTED || status==HF_ACT_QUEUED;
}
static void ml_utility_aux_tick(HfMod *mod,MlUtilityUnit *s,float dt){
 if(!s->caretaker && !s->shepherd)return;
 const HfApi *api=HF_API(mod);
 HfHealthManager *health;int hp,max;
 if(!ml_utility_health(mod,s->entity,&health,&hp,&max))return;
 s->quiet+=dt;

 if(s->last_hp>(uint32_t)hp){
  s->quiet=0.f;s->repair_timer=0.f;
  if(s->shepherd && ml_coop_role!=HF_SESSION_JOINER && s->shepherd_cooldown<=0.f &&
     s->shepherd_pending<=0.f && s->last_hp-(uint32_t)hp>=(uint32_t)((max*15+99)/100)){
   s->shepherd_pending=4.f;
   s->shepherd_retry=0.f;
   s->shepherd_launch=0;
  }
 }
 if(s->shepherd_pending>0.f){
  s->shepherd_pending-=dt;
  s->shepherd_retry-=dt;
  if(s->shepherd_retry<=0.f){
   float point[3];
   int status=0;
   if(ml_utility_origin(mod,s->unit,ML_SOCKET_LEFT,point)){
    if(s->shepherd_launch && api->spawn_projectile && ml_shepherd_ready){
     for(unsigned i=0;i<3;i++)point[i]+=4.f*s->shepherd_direction[i];
     point[2]+=.6f;
     status=api->spawn_projectile(mod,ml_shepherd_round,point,s->shepherd_direction);
    }else if(!s->shepherd_launch && api->spawn_explosion)
  status=ml_coop_effect_explode(mod,HF_EXPLOSION_G3_SMOKE_DETONATION,point);
   }
   if(status==HF_ACT_WAITING)s->shepherd_retry=.25f;
   else{
    s->shepherd_pending=0.f;
    if(ml_utility_accepted(status))s->shepherd_cooldown=15.f;
   }
  }
 }
 s->last_hp=(uint32_t)hp;
 if(s->caretaker && ml_utility_heal && s->quiet>=20.f && hp<max && s->repair_ticks<50){
  s->repair_timer+=dt;
  if(s->repair_timer>=1.f){
   ml_utility_heal(health,s->entity,.01f);
   s->repair_ticks++;
   s->repair_timer-=1.f;
  }
 }else s->repair_timer=0.f;
}
static void ml_shepherd_request(MlUtilityUnit *s,const float direction[3]){
 if(!s->shepherd || s->shepherd_cooldown>0.f || s->shepherd_pending>0.f || !ml_shepherd_ready)return;
 const float length2=direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2];
 if(!(length2>.8f && length2<1.2f))return;
 const float length=__builtin_sqrtf(length2);
 for(unsigned i=0;i<3;i++)s->shepherd_direction[i]=direction[i]/length;
 s->shepherd_launch=1;
 s->shepherd_pending=4.f;
 s->shepherd_retry=0.f;
}
static void ml_utility_request(HfMod *mod,MlUtilityUnit *s,const MlSnapshot *snap,const float *direction){
 const HfApi *api=HF_API(mod);
 float cd=exolab_support_cooldown_multiplier(s->entity,s->unit);
 uint32_t socket=(s->support==1 || s->support==2 || s->support==ML_SUPPORT_INCENDIARY)?ML_SOCKET_TOP:ML_SOCKET_RIGHT;
 float point[3];
 uint32_t launcher=ml_equipment_support_model(s->entity,s->unit);
 if(!(launcher && s->support==4 &&
      ml_utility_node_position(mod,launcher,0xb91f5b76u,point)) &&
    !ml_utility_origin(mod,s->unit,socket,point))return;
 if(s->support==1){
  float root[3];
  if(ml_smoke_read_node(mod,s->unit,0,root) && exolab_utility_repulse(mod,s->entity,root))
   s->cooldown=15.f*cd;
  else api->log(mod,"EXOLAB REPULSOR: activation unavailable for chassis=%u",s->entity);
 }else if(s->support==2 || s->support==ML_SUPPORT_INCENDIARY){
  if(!s->charges || !api->spawn_explosion)return;
  float root[3];
  s->model_pattern=ml_spread_salvo(mod,s->entity,s->unit,12.f,point[2]-.5f,s->spread_points);
  if(!s->model_pattern && ml_smoke_get_basis(mod,s->unit,root,s->forward)!=1)return;
  for(int i=0;i<3;i++)s->origin[i]=point[i];
  if(s->model_pattern)api->log(mod,"EXOLAB FUMIGATOR: salvo anchored to four launcher tubes");
  s->burst=1;s->spread_spent=0;s->delay=0.f;s->age=0.f;
 }else if(s->support==3){
  const MlRuntimeApi *r=mechlab_get_api(ML_RUNTIME_ABI);
  MlVentResult removed={.size=sizeof removed};
  if(snap->heat<=0.f || !r || !r->vent(s->entity,s->unit,.75f,0.f,&removed))return;
  s->cooldown=45.f*cd;
  /* Stock smoke is the temporary vent cloud; never use a damaging blast. */
  if(api->spawn_explosion)ml_coop_effect_explode(mod,HF_EXPLOSION_G3_SMOKE_DETONATION,point);
 }else if(s->support==4 && s->charges && api->spawn_projectile){
  float root[3],ahead[2];
  if(ml_smoke_get_basis(mod,s->unit,root,ahead)!=1)return;
  /* Place the muzzle beyond the front-right hull plane and above the shoulder. */
  float forward=(point[0]-root[0])*ahead[0]+(point[1]-root[1])*ahead[1];
  float advance=forward<4.f?4.f-forward:0.f;
  point[0]+=advance*ahead[0]+.65f*ahead[1];
  point[1]+=advance*ahead[1]-.65f*ahead[0];
  point[2]+=.60f;
  if(direction){
   float length2=direction[0]*direction[0]+direction[1]*direction[1]+direction[2]*direction[2];
   if(!(length2>.8f && length2<1.2f))return;
   float length=__builtin_sqrtf(length2);
   for(unsigned i=0;i<3;i++)s->ems_direction[i]=direction[i]/length;
  }else if(!exolab_utility_aim(mod,s->entity,point,s->ems_direction))return;
  if(s->ems_direction[0]*ahead[0]+s->ems_direction[1]*ahead[1]<.05f)return;
  for(int i=0;i<3;i++)s->ems_position[i]=point[i];
  s->ems_pending=1;s->age=s->delay=0.f;
 }
}
static void ml_utility_ems_tick(HfMod *mod,MlUtilityUnit *s,float dt){
 s->age+=dt;s->delay-=dt;
 if(s->age>=4.f){s->ems_pending=0;return;}
 if(s->delay>0.f)return;
 uint32_t round=ml_pacifier_round?ml_pacifier_round:HF_PROJECTILE_AM23_EMS_MORTAR_SENTRY;
 int status=HF_API(mod)->spawn_projectile(mod,round,s->ems_position,s->ems_direction);
 if(status==HF_ACT_WAITING){s->delay=.25f;return;}
 s->ems_pending=0;
 if(ml_utility_accepted(status)){
  exolab_coop_projectile_fx(mod,ML_PROJECTILE_FX_PACIFIER,s->entity,s->ems_position,s->ems_direction);
  s->charges--;s->cooldown=15.f*exolab_support_cooldown_multiplier(s->entity,s->unit);
 }
}
static void ml_utility_explosion_effect(HfMod *mod,const HfExplosionEvent *event,void *unused){
 (void)unused;
 if(!event || !event->type || ml_coop_role!=HF_SESSION_HOST ||
    HF_API(mod)->game_state(mod)!=HF_STATE_MISSION)return;
 if(event->type==ml_shepherd_blast)ml_coop_effect_send(mod,ML_EFFECT_SMOKE,event->position);
 else if(event->type==ml_pacifier_expiry)
  ml_coop_effect_send(mod,ML_EFFECT_EMS,event->position);
}
int exolab_reticle_hit_unit(HfMod*,const float[3],const float[3],float,const uint32_t[5],float[3],float*,uint32_t*);
static void ml_perimeter_ground(HfMod *mod,const MlUtilityUnit *s,float point[3],int remote){
 const float origin[3]={point[0],point[1],point[2]+(remote?4.f:2.f)};
 const float down[3]={0.f,0.f,-1.f};
 const uint32_t own[5]={s->unit};
 float hit[3];
 uint32_t unit=0;
 const int result=exolab_reticle_hit_unit(mod,origin,down,24.f,own,hit,NULL,&unit);
 /* A hit on a scene unit may be a target or prop. Preserve the burst
    at the lowered preset position when we cannot confirm terrain. */
 if(result==1 && (remote || !unit || unit==UINT32_MAX))point[2]=hit[2]+(remote?.25f:-.20f);
 else point[2]-=1.5f;
}
uint32_t exolab_helldiver_avatar_for_peer(uint64_t);
static int ml_perimeter_remote_explode(HfMod *mod,const MlUtilityUnit *s,const float point[3]){
 const HfApi *api=HF_API(mod);
 const HfLoadoutPackage *package=hf_record(mod,HF_ENTITY_G8_IMMOLATION,HfLoadoutPackage);
 HfFn_RequestExplosion request=hf_fn_RequestExplosion(mod);
 HfExplosionQueue *queue=hf_global_ExplosionQueue(mod);
 uint32_t owner=exolab_helldiver_avatar_for_peer(s->remote_peer),count;
 if(!owner || !request || !queue || !package || !package->package)
  return ml_coop_effect_explode(mod,HF_EXPLOSION_G8_IMMOLATION_DETONATION,point);
 if(api->load_package(mod,package->package)!=HF_PACKAGE_RESIDENT ||
    api->read((uintptr_t)&queue->count,&count,sizeof count) || count>=256)return HF_ACT_WAITING;
 request(queue,point,HF_EXPLOSION_G8_IMMOLATION_DETONATION,s->entity,owner,s->remote_peer,0,0,1,0,0,0,0,0,0);
 ml_coop_effect_send(mod,ML_EFFECT_INCENDIARY,point);
 return HF_ACT_REQUESTED;
}
static void ml_utility_spread_tick(HfMod *mod,MlUtilityUnit *s,float dt,int remote){
 s->age+=dt;s->delay-=dt;
 if(s->age>=4.f){s->burst=0;return;}
 if(s->delay>0.f)return;
 float v[3]={s->origin[0],s->origin[1],s->origin[2]-.5f};
 if(s->model_pattern){
  for(unsigned axis=0;axis<3;axis++)v[axis]=s->spread_points[s->burst-1][axis];
 }else{
  const float lateral=(float)((int)s->burst*2-5)*2.5f;
  v[0]+=12.f*s->forward[0]+lateral*s->forward[1];
  v[1]+=12.f*s->forward[1]-lateral*s->forward[0];
 }
 const uint32_t explosion=s->support==ML_SUPPORT_INCENDIARY?
  HF_EXPLOSION_G8_IMMOLATION_DETONATION:HF_EXPLOSION_G4_GAS_DETONATION;
 if(s->support==ML_SUPPORT_INCENDIARY)ml_perimeter_ground(mod,s,v,remote);
 int result=remote && s->support==ML_SUPPORT_INCENDIARY?
  ml_perimeter_remote_explode(mod,s,v):ml_coop_effect_explode(mod,explosion,v);
 if(result==HF_ACT_WAITING){s->delay=.25f;return;}
 if(!ml_utility_accepted(result)){s->burst=0;return;}
 if(s->support==ML_SUPPORT_INCENDIARY && ml_coop_role==HF_SESSION_HOST){
  const float up[3]={0.f,0.f,1.f};
  const float pool[3]={v[0],v[1],v[2]+.4f};
  exolab_coop_projectile_fx(mod,ML_PROJECTILE_FX_PERIMETER_POOL,s->entity,pool,up);
 }
 if(!s->spread_spent){
  s->spread_spent=1;
  s->charges--;
  s->cooldown=20.f*exolab_support_cooldown_multiplier(s->entity,s->unit);
 }
 s->burst=s->burst==4?0:s->burst+1;
 s->delay=.20f;
}
static struct {uint64_t peer;uint32_t network;} ml_remote_smoke[64];
static void ml_coop_utility_receive(HfMod *mod,const HfMessageEvent *event){
 if(!event->from || event->bytes!=sizeof(MlCoopUtilityMessage))return;
 const HfApi *api=HF_API(mod);
 MlCoopUtilityMessage msg;
 __builtin_memcpy(&msg,event->data,sizeof msg);
 if(msg.kind!=ML_COOP_UTILITY_MESSAGE || msg.network>=0x7fffu)return;
 if(ml_coop_role==HF_SESSION_JOINER && msg.action==ML_COOP_MELTDOWN_ACK){
  if(ml_coop_from_host(mod,event->from) && msg.network==ml_coop_last_pilot.network){
   ml_meltdown_ack_entity=ml_coop_last_pilot.entity;
   ml_meltdown_ack_unit=ml_coop_last_pilot.unit;
  }
  return;
 }
 if(ml_coop_role==HF_SESSION_JOINER && msg.action==ML_COOP_UTILITY_STATE){
  if(!ml_coop_from_host(mod,event->from) || msg.network!=ml_coop_last_pilot.network || !ml_coop_last_pilot.entity ||
     !(msg.cooldown>=0.f && msg.cooldown<=120.f))return;
  if(msg.direction[0]==ML_COOP_SMOKE && msg.charges<=g_smoke.maximum &&
     g_smoke.entity==ml_coop_last_pilot.entity){
   g_smoke.charges=msg.charges;
   g_smoke.cooldown=msg.cooldown;
  }else if(msg.direction[0]==ML_COOP_SUPPORT && ml_last_support_unit &&
           ml_last_support_unit->entity==ml_coop_last_pilot.entity &&
           msg.charges<=ml_last_support_unit->maximum){
   ml_last_support_unit->charges=msg.charges;
   ml_last_support_unit->cooldown=msg.cooldown;
  }
  return;
 }
 if(ml_coop_role!=HF_SESSION_HOST || !api->entity_of_network ||
    (msg.action!=ML_COOP_SUPPORT && msg.action!=ML_COOP_SMOKE && msg.action!=ML_COOP_MELTDOWN &&
     msg.action!=ML_COOP_SHEPHERD))return;
 uint32_t entity=api->entity_of_network(mod,msg.network);
 MlTurretEntity chassis;
 if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&chassis) ||
    chassis.network!=msg.network || !chassis.unit || !ml_coop_chassis_profile(chassis.resource) ||
    entity==ml_coop_last_pilot.entity ||
    !ml_coop_peer_driving(mod,event->from,entity)){
  api->log(mod,"EXOLAB COOP: action=%u network=%u refused (driver or chassis unresolved)",msg.action,msg.network);
  return;
 }
 if(msg.action==ML_COOP_MELTDOWN){
  MlPrometheusHull *h=ml_prometheus_find(entity);
  if(!h || h->resource!=chassis.resource)return;
  ml_prometheus_observe(mod,h);
  if(!h->armed)return;
  if(!h->meltdown)api->log(mod,"EXOLAB PROMETHEUS: accepted remote meltdown net=%u",msg.network);
  h->meltdown=1;
  const MlCoopUtilityMessage ack={.kind=ML_COOP_UTILITY_MESSAGE,.network=msg.network,.action=ML_COOP_MELTDOWN_ACK};
  api->send(mod,event->from,&ack,sizeof ack);
  return;
 }
 const MlSnapshot snap={.entity=entity,.unit=chassis.unit};
 if(msg.action==ML_COOP_SHEPHERD){
  MlUtilityUnit *s=ml_utility_bind(mod,&snap);
  if(s && s->shepherd){
   s->remote_peer=event->from;s->remote_network=msg.network;
   ml_shepherd_request(s,msg.direction);
  }
 }else if(msg.action==ML_COOP_SMOKE){
  const MlProfile *profile=ml_coop_chassis_profile(chassis.resource);
  if(!ml_smoke_selected(profile))return;
  unsigned i=entity%64;
  MlSmokeUtility *s=&ml_smoke_sessions[i].smoke;
  ml_smoke_bind(s,entity,chassis.unit,
                ml_utility_reserve(ML_SMOKE_AMMO,ml_native_profile_passives(profile).utility_ammo_mul));
  if(s->entity==entity && s->unit==chassis.unit && !ml_remote_smoke[i].peer){
   s->cooldown-=ml_coop_clock-ml_smoke_sessions[i].tick;
   if(s->cooldown<0.f)s->cooldown=0.f;
  }
  ml_remote_smoke[i].peer=event->from;ml_remote_smoke[i].network=msg.network;
  if(!s->active || s->entity!=entity){
   s->prev_down=0;
   if(ml_smoke_step(s,entity,chassis.unit,1,1,1,0.f))ml_smoke_fire(mod,s,&snap);
  }
  ml_coop_utility_state(mod,event->from,msg.network,ML_COOP_SMOKE,s->charges,s->cooldown);
 }else{
  MlUtilityUnit *s=ml_utility_bind(mod,&snap);
  if(!s || (s->support!=2 && s->support!=4 && s->support!=ML_SUPPORT_INCENDIARY))return;
  s->remote_peer=event->from;s->remote_network=msg.network;
  if(!s->burst && !s->ems_pending && s->cooldown<=0.f && s->charges){
   ml_utility_request(mod,s,&snap,msg.direction);
   if(s->burst || s->ems_pending)
    ml_coop_entity_event(mod,"support_relay_accepted",entity,"host","remote pilot ability queued");
  }
  ml_coop_utility_state(mod,event->from,msg.network,ML_COOP_SUPPORT,s->charges,s->cooldown);
 }
}
static void ml_coop_utility_host_tick(HfMod *mod,float dt){
 if(ml_coop_role!=HF_SESSION_HOST || !(dt>0.f && dt<=.3f))return;
 for(unsigned i=0;i<64;i++){
  MlSmokeUtility *s=&ml_smoke_sessions[i].smoke;
  if(!ml_remote_smoke[i].peer || !s->entity)continue;
  if(g_smoke.entity==s->entity){ml_remote_smoke[i].peer=0;continue;}
  uint32_t charges=s->charges;
  if(ml_smoke_step(s,s->entity,s->unit,1,1,0,dt)){
   if(ml_coop_peer_driving(mod,ml_remote_smoke[i].peer,s->entity)){
    const MlSnapshot snap={.entity=s->entity,.unit=s->unit};
    ml_smoke_fire(mod,s,&snap);
   }else ml_smoke_abort(s);
  }
  if(charges!=s->charges)ml_coop_utility_state(mod,ml_remote_smoke[i].peer,ml_remote_smoke[i].network,
                                            ML_COOP_SMOKE,s->charges,s->cooldown);
  ml_smoke_sessions[i].tick=ml_coop_clock;
 }
 for(unsigned i=0;i<sizeof ml_utility_units/sizeof ml_utility_units[0];i++){
  MlUtilityUnit *s=&ml_utility_units[i];
  if(!s->remote_peer || s==ml_last_support_unit)continue;
  if(s->shepherd){
   if(ml_coop_peer_driving(mod,s->remote_peer,s->entity))ml_utility_aux_tick(mod,s,dt);
   else s->shepherd_pending=0.f;
  }

  if(!s->burst && !s->ems_pending)continue;
  if(s->delay<=dt && !ml_coop_peer_driving(mod,s->remote_peer,s->entity)){
   s->burst=0;s->ems_pending=0;continue;
  }
  uint32_t charges=s->charges;
  if(s->burst)ml_utility_spread_tick(mod,s,dt,1);
  if(s->ems_pending)ml_utility_ems_tick(mod,s,dt);
  if(charges!=s->charges)ml_coop_utility_state(mod,s->remote_peer,s->remote_network,
                                            ML_COOP_SUPPORT,s->charges,s->cooldown);
 }
}
static void ml_utility_actions_tick(HfMod *mod,int piloting,int blocked,float dt,const MlSnapshot *snap){
 if(dt>0.f && dt<=.3f)for(unsigned i=0;i<sizeof ml_utility_units/sizeof ml_utility_units[0];++i){
  MlUtilityUnit *s=&ml_utility_units[i];
  if(!s->entity)continue;
  if(s->cooldown>0.f){s->cooldown-=dt;if(s->cooldown<0.f)s->cooldown=0.f;}
  if(s->shepherd_cooldown>0.f){s->shepherd_cooldown-=dt;if(s->shepherd_cooldown<0.f)s->shepherd_cooldown=0.f;}
 }
 int down=exolab_binding_down(ML_BIND_SUPPORT);
 int edge=down && !ml_support_down;
 ml_support_down=down;
 int aux_down=exolab_binding_down(ML_BIND_AUXILIARY);
 int aux_edge=aux_down && !ml_shepherd_down;
 ml_shepherd_down=aux_down;
 uint32_t display=0,runtime_state=0;int seer=0;
 if(ml_last_support_unit && (!piloting || ml_last_support_unit->unit!=snap->unit)){
  ml_last_support_unit->burst=0;ml_last_support_unit->ems_pending=0;
  ml_last_support_unit->shepherd_pending=0.f;
  ml_last_support_unit->coolant_active=0;
  ml_last_support_unit->coolant_time=0.f;
  ml_last_support_unit=0;
 }
 if(piloting && dt>0.f && dt<=.3f){
  MlUtilityUnit *s=ml_utility_bind(mod,snap);
  if(s){
   ml_last_support_unit=s;
   display=s->support;
   if((seer=s->seer && !blocked)){
    s->seer_delay-=dt;
    if(s->seer_delay<=0.f){
     uint32_t markers[10]={0};
     unsigned count=exolab_seer_scan(mod,s->entity,s->unit,markers);
     for(unsigned i=0;i<10;i++)__atomic_store_n(&g_seer_marks[i],markers[i],__ATOMIC_RELEASE);
     __atomic_store_n(&g_seer_count,count,__ATOMIC_RELEASE);
     s->seer_delay=.10f;
    }
   }
 
   ml_utility_aux_tick(mod,s,dt);
   if(s->shepherd && aux_edge && !blocked){
    float direction[3],origin[3];
    if(ml_utility_origin(mod,s->unit,ML_SOCKET_LEFT,origin) &&
       exolab_utility_aim(mod,s->entity,origin,direction)){
     if(ml_coop_role==HF_SESSION_JOINER)
      ml_coop_utility_send(mod,ML_COOP_SHEPHERD,ml_coop_last_pilot.network,direction);
     else ml_shepherd_request(s,direction);
    }
   }
   const int cooling=s->support==6 && down && !blocked && s->charges && snap->heat>0.f;
   if(cooling){
    if(!s->coolant_active && ml_pilot_sfx_available[ML_CUE_COOLANT])
     ml_pilot_audio_start(ML_CUE_COOLANT,0);
    s->coolant_time+=dt;
    const MlRuntimeApi *runtime=mechlab_get_api(ML_RUNTIME_ABI);
    float heat=snap->heat;
    while(s->coolant_time>=.25f && s->charges && heat>0.f && runtime &&
          runtime->adjust(s->entity,s->unit,-5.f,0.f)){
     s->coolant_time-=.25f;
     --s->charges;
     heat-=5.f;
    }
   }else s->coolant_time=0.f;
   s->coolant_active=cooling;
   if(s->unavailable>0.f)s->unavailable-=dt;
   int relay=ml_coop_role==HF_SESSION_JOINER && (s->support==2 || s->support==4 || s->support==ML_SUPPORT_INCENDIARY);
   if(relay && edge && !blocked && s->cooldown<=0.f && s->charges){
    float view[16],focal;
    const float *direction=NULL;
    if(s->support==4 && exolab_utility_camera(mod,view,&focal))direction=&view[4];
    if((s->support==4 && !direction) ||
       !ml_coop_utility_send(mod,ML_COOP_SUPPORT,ml_coop_last_pilot.network,direction))s->unavailable=1.5f;
    else ml_coop_entity_event(mod,"support_relay",s->entity,"pilot","request queued for host");
   }
   if(!relay && !blocked && edge && s->support && s->support!=6 && !s->burst && !s->ems_pending &&
      s->cooldown<=0.f && (!s->maximum || s->charges)){
    ml_utility_request(mod,s,snap,NULL);
    if(s->burst || s->ems_pending || s->cooldown>0.f)
     ml_coop_entity_event(mod,"support_requested",s->entity,"pilot","ability accepted or queued");
    else s->unavailable=1.5f;
   }
   if(s->burst)ml_utility_spread_tick(mod,s,dt,0);
   if(s->ems_pending)ml_utility_ems_tick(mod,s,dt);
   runtime_state=(s->burst||s->ems_pending||cooling)?2:s->cooldown>0.f?3:(s->maximum&&!s->charges)?4:s->unavailable>0.f?5:1;
   __atomic_store_n(&g_support_charges,s->charges,__ATOMIC_RELEASE);
   __atomic_store_n(&g_support_maximum,s->maximum,__ATOMIC_RELEASE);
   __atomic_store_n(&g_support_cooldown,(uint32_t)(s->cooldown+.999f),__ATOMIC_RELEASE);
  }
 }
 exolab_utility_camera_use(seer);
 if(!seer)__atomic_store_n(&g_seer_count,0,__ATOMIC_RELEASE);
 __atomic_store_n(&g_support_runtime_state,runtime_state,__ATOMIC_RELEASE);
 __atomic_store_n(&g_support_display,display,__ATOMIC_RELEASE);
}
static void ml_utility_actions_reset(void){
 for(unsigned i=0;i<sizeof ml_utility_units/sizeof ml_utility_units[0];i++)ml_utility_units[i]=(MlUtilityUnit){0};
 ml_support_down=0;
 ml_shepherd_down=0;
 __builtin_memset(ml_remote_smoke,0,sizeof ml_remote_smoke);
 exolab_utility_camera_use(0);
 ml_last_support_unit=0;
 __atomic_store_n(&g_seer_count,0,__ATOMIC_RELEASE);
 __atomic_store_n(&g_support_display,0,__ATOMIC_RELEASE);
}

static unsigned ml_crate_refill_charges(uint32_t *charges,uint32_t maximum){
 if(!maximum || *charges>=maximum)return 0;
 unsigned refill=(maximum+9u)/10u;
 unsigned missing=maximum-*charges;
 if(refill>missing)refill=missing;
 *charges+=refill;
 return refill;
}

/* Utility state follows the hull. The host also publishes it for unboarded
 * previews and for joiners taking over an existing vehicle. */
typedef struct {
 uint64_t resource;
 uint32_t support_count,support_max,smoke_count,smoke_max;
 uint32_t support_seconds,smoke_seconds;
} MlHullUtilityState;

static uint64_t ml_hull_utility_key(uint32_t network){
 return UINT64_C(0x4558555400000000)|network;
}

static MlSmokeUtility *ml_utility_smoke_for(const MlProfile *profile,uint32_t entity,uint32_t unit){
 if(!profile || !ml_smoke_selected(profile))return NULL;
 if(g_smoke.entity==entity && g_smoke.unit==unit)return &g_smoke;
 unsigned index=entity%64;
 MlSmokeUtility *s=&ml_smoke_sessions[index].smoke;
 if(s->entity!=entity || s->unit!=unit){
  ml_smoke_bind(s,entity,unit,ml_utility_reserve(ML_SMOKE_AMMO,ml_native_profile_passives(profile).utility_ammo_mul));
  ml_smoke_sessions[index].tick=ml_coop_clock;
 }
 return s;
}

static int ml_hull_utility_state(HfMod *mod,uint32_t entity,uint32_t unit,MlHullUtilityState *out,int publish){
 const HfApi *api=HF_API(mod);
 MlTurretEntity d;
 if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&d) || d.unit!=unit)return 0;
 const MlProfile *profile=ml_coop_chassis_profile(d.resource);
 if(!profile)return 0;
 const uint64_t key=ml_hull_utility_key(d.network);
 if(ml_coop_role==HF_SESSION_JOINER && d.network<0x7fff && api->share_get &&
    api->share_get(mod,key,out,sizeof *out)==sizeof *out && out->resource==d.resource)return 1;
 const MlSnapshot snap={.entity=entity,.unit=unit};
 MlUtilityUnit *support=ml_utility_bind(mod,&snap);
 MlSmokeUtility *smoke=ml_utility_smoke_for(profile,entity,unit);
 *out=(MlHullUtilityState){.resource=d.resource};
 if(support){
  out->support_count=support->charges;out->support_max=support->maximum;
  out->support_seconds=(uint32_t)(support->cooldown+.999f);
 }
 if(smoke){
  float remaining=smoke->cooldown;
  if(smoke!=&g_smoke)remaining-=ml_coop_clock-ml_smoke_sessions[entity%64].tick;
  out->smoke_count=smoke->charges;out->smoke_max=smoke->maximum;
  out->smoke_seconds=remaining>0.f?(uint32_t)(remaining+.999f):0;
 }
 if(publish && ml_coop_role==HF_SESSION_HOST && d.network<0x7fff && api->share_set){
  MlHullUtilityState prior;
  if(!api->share_get || api->share_get(mod,key,&prior,sizeof prior)!=sizeof prior ||
     __builtin_memcmp(&prior,out,sizeof prior))ml_service_share(mod,key,out,sizeof *out);
 }
 return 1;
}

static void ml_utility_sync_tick(HfMod *mod,uint32_t state,int piloting,const MlSnapshot *snap,float dt){
 static float wait;
 if(state!=HF_STATE_MISSION){
  wait=0.f;return;
 }
 wait-=dt;
 if(wait>0.f)return;
 wait=.25f;
 if(ml_coop_role==HF_SESSION_HOST){
  for(unsigned i=0;i<64;i++){
   MlTurretChassis *row=&ml_turret_chassis[i];
   MlTurretEntity d;
   MlHullUtilityState utility;
   if(row->entity && ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),row->entity,&d) &&
      d.resource==row->resource && d.unit)
    ml_hull_utility_state(mod,d.entity,d.unit,&utility,1);
  }
 }else if(ml_coop_role==HF_SESSION_JOINER && piloting){
  MlHullUtilityState utility={0};
  if(!ml_hull_utility_state(mod,snap->entity,snap->unit,&utility,0))return;
  MlUtilityUnit *s=ml_last_support_unit;
  if(s && s->unit==snap->unit && (s->support==2 || s->support==4 || s->support==ML_SUPPORT_INCENDIARY) &&
     utility.support_max==s->maximum && utility.support_count<=s->maximum){
   s->charges=utility.support_count;s->cooldown=(float)utility.support_seconds;
  }
  if(g_smoke.unit==snap->unit && utility.smoke_max==g_smoke.maximum && utility.smoke_count<=g_smoke.maximum){
   g_smoke.charges=utility.smoke_count;g_smoke.cooldown=(float)utility.smoke_seconds;
  }
 }
}

unsigned exolab_crate_refill_utilities(HfMod *mod,uint32_t entity,uint32_t unit){
 MlTurretEntity d;
 if(!ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&d) || d.unit!=unit)return 0;
 const MlSnapshot snap={.entity=entity,.unit=unit};
 MlUtilityUnit *support=ml_utility_bind(mod,&snap);
 MlSmokeUtility *smoke=ml_utility_smoke_for(ml_coop_chassis_profile(d.resource),entity,unit);
 unsigned added=0;
 if(smoke){
  added=ml_crate_refill_charges(&smoke->charges,smoke->maximum);
  if(added && smoke==&g_smoke)__atomic_store_n(&g_smoke_charges,g_smoke.charges,__ATOMIC_RELEASE);
 }
 if(support)added+=ml_crate_refill_charges(&support->charges,support->maximum);
 if(added){MlHullUtilityState updated;ml_hull_utility_state(mod,entity,unit,&updated,1);}
 return added;
}

void exolab_crate_utility_ammo(HfMod *mod,uint32_t entity,uint32_t unit,uint8_t ammo[2]){
 MlHullUtilityState state={0};
 if(!ml_hull_utility_state(mod,entity,unit,&state,0))return;
 if(state.support_max)ammo[0]=(uint8_t)(100u*state.support_count/state.support_max);
 if(state.smoke_max)ammo[1]=(uint8_t)(100u*state.smoke_count/state.smoke_max);
}
#endif



