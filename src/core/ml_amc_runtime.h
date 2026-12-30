#ifndef EXOLAB_AMC_RUNTIME_H
#define EXOLAB_AMC_RUNTIME_H
#include "ml_amc_poses.h"

int exolab_amc_scope_active(uint32_t);
int exolab_optics_active(uint32_t);
unsigned exolab_camera_arm_edges(void);
float sinf(float);
float cosf(float);
static HfFn_WeaponDataRecord ml_amc_native_data;
static uint32_t ml_amc_scoped[2];
static int ml_amc_scope_side=-1;
static unsigned ml_amc_keys,ml_amc_pending;
static float ml_amc_pending_time;
static uint32_t ml_amc_scope_hull;
static void ml_expansion_howitzer_reload(HfMod*,MlExpansionArm*,const void*,HfWeaponManager*,
                                        HfFn_MagazineRounds,int,float,float);

static void *ml_amc_weapon_data(void *descriptor){
 void *data=ml_amc_native_data(descriptor);
 if(!data || (!ml_amc_scoped[0] && !ml_amc_scoped[1]))return data;
 MlCombatOwner identity;
 if(!descriptor || HF_API(g_mod)->read((uintptr_t)descriptor,&identity,sizeof identity) ||
    !identity.entity || (identity.entity!=ml_amc_scoped[0] && identity.entity!=ml_amc_scoped[1]))return data;
 static _Thread_local HfWeaponData scoped;
 if(HF_API(g_mod)->read((uintptr_t)data,&scoped,sizeof scoped))return data;
 scoped.horizontal_spread=scoped.vertical_spread=scoped.sway=0.f;
 return &scoped;
}

static uint32_t ml_amc_scope_tick(HfMod *mod,uint32_t hull,uint32_t unit,int blocked,const uint32_t children[5],float dt){
 const unsigned keys=(exolab_binding_down(ML_BIND_ARM_LEFT_SECONDARY)?1u:0u) |
                     (exolab_binding_down(ML_BIND_ARM_RIGHT_SECONDARY)?2u:0u);
 const unsigned fallback=(__atomic_load_n(&ml_binding_remap_mask,__ATOMIC_ACQUIRE)>>ML_BIND_ARM_LEFT_SECONDARY)&3u;
 const unsigned message=exolab_camera_arm_edges() & ~fallback;
 unsigned edge=(keys & ~ml_amc_keys) | (message & ~ml_amc_keys);
 ml_amc_keys=keys;
 if(hull!=ml_amc_scope_hull){
  ml_amc_scope_side=-1;
  ml_amc_scope_hull=hull;
  ml_amc_pending=0;
 }
 ml_amc_scoped[0]=ml_amc_scoped[1]=0;
 if(!hull)return 0;
 edge=hsg_secondary(mod,hull,unit,children,edge,blocked || ml_health_map_open() || !ml_mouse_game_window());
 if(dt>0.f && dt<.3f)ml_amc_pending_time-=dt;
 if(ml_amc_pending_time<=0.f)ml_amc_pending=0;
 if(edge && ml_amc_pending_time<=0.f){ml_amc_pending=edge;ml_amc_pending_time=.25f;}
 if(blocked)return 0;
 MlCombatOwner arms[2]={{0}};
 for(unsigned i=0;i<2;i++){
  if(!ml_combat_owner(mod,children[i],&arms[i]) || ml_expansion_feed(arms[i].resource)!=MLA_AMC_FEED)
   arms[i]=(MlCombatOwner){0};
 }
 if(ml_amc_pending){
  /* A mapped press may arrive on the same frame as a stock weapon switch. */
  const unsigned side=(ml_amc_pending&1u)?0u:1u;
  if(arms[side].unit){
   ml_amc_scope_side=ml_amc_scope_side==(int)side?-1:(int)side;
   HF_API(mod)->log(mod,"EXOLAB AMC: secondary side=%u scope=%d unit=%u",side,ml_amc_scope_side,arms[side].unit);
   ml_amc_pending=0;
  }
 }
 if(ml_amc_scope_side<0)return 0;
 const uint32_t scope=arms[ml_amc_scope_side].unit;
 if(!scope){ml_amc_scope_side=-1;return 0;}
 if(exolab_amc_scope_active(unit)){
  ml_amc_scoped[0]=arms[0].entity;
  ml_amc_scoped[1]=arms[1].entity;
 }
 return scope;
}

static void ml_amc_pose(HfMod *mod,const MlExpansionArm *arm,unsigned side,int reload,float seconds){
 HfFn_UnitSetLocalPosition position=hf_fn_UnitSetLocalPosition(mod);
 HfFn_UnitSetLocalRotation rotation=hf_fn_UnitSetLocalRotation(mod);
 if(!position || !rotation)return;
 const unsigned last=reload?120u:12u;
 const float (*poses)[3][7]=reload?ml_amc_reload[side]:ml_amc_fire[side];
 float frame=seconds>0.f?seconds*24.f:0.f;
 if(frame>(float)last)frame=(float)last;
 const unsigned first=(unsigned)frame,next=first<last?first+1:first;
 const float fraction=frame-(float)first;
 const uint32_t hashes[]={1324870272u,1771891094u,2996971140u};
 for(unsigned i=0;i<3;i++){
  _Alignas(16) float pose[16],p[4]={0},q[4];
  uint32_t node;
  if(!exolab_rig_socket_info(mod,arm->unit,hashes[i],&node,pose))continue;
  for(unsigned j=0;j<3;j++)p[j]=poses[first][i][j]+fraction*(poses[next][i][j]-poses[first][i][j]);
  float dot=0.f,length=0.f;
  for(unsigned j=3;j<7;j++)dot+=poses[first][i][j]*poses[next][i][j];
  for(unsigned j=0;j<4;j++){
   const float a=poses[first][i][3+j],b=poses[next][i][3+j];
   q[j]=a+fraction*((dot<0.f?-b:b)-a);
   length+=q[j]*q[j];
  }
  position(arm->unit,(int32_t)node,p);
  if(length>.1f){
   const float inv=1.f/__builtin_sqrtf(length);
   for(unsigned j=0;j<4;j++)q[j]*=inv;
   rotation(arm->unit,(int32_t)node,q);
  }
 }
}

static int ml_amc_bank(HfMod *mod,float dt){
 static int attempted,ready;
 if(attempted)return ready;
 if(!ml_warhorn_prepare(mod,dt) || !ml_horn_load_bank || !g_sfx_root[0])return 0;
 attempted=1;
 static _Alignas(16) char bytes[3*1024*1024];
 char path[ML_PATH];
 ml_copy(path,sizeof path,g_sfx_root);
 ml_cat(path,sizeof path,"exolab_amc.bnk");
 const int size=ml_read_file(path,bytes,sizeof bytes);
 uint32_t id=0;
 ready=size>=8 && !__builtin_memcmp(bytes,"BKHD",4) && ml_horn_load_bank(bytes,(uint32_t)size,&id)==1;
 HF_API(mod)->log(mod,"EXOLAB AMC: audio bank ready=%d id=%u",ready,id);
 return ready;
}

static uint32_t ml_amc_sound(HfMod *mod,const MlExpansionArm *arm,uint32_t hull,int reload){
 if(!ml_amc_bank(mod,0.f))return 0;
 static const char *const cues[]={
  "somethinglurks_exolab_amc_reload","somethinglurks_exolab_amc_reload_fast",
  "somethinglurks_exolab_amc_reload_double"
 };
 const uint32_t event=hf_wwise_id(reload?cues[arm->reload_tier]:"somethinglurks_exolab_amc_fire");
 uint32_t voice=ml_audio_post(mod,arm->unit,event,ML_HORN_ROOT,0,NULL);
 return voice?voice:ml_audio_post(mod,hull,event,ML_HORN_ROOT,0,NULL);
}

static void ml_amc_camera_audio(HfMod *mod,uint32_t unit,uint32_t scope,float dt){
 static uint32_t previous_scope;
 static int previous_mode;
 const int mode=exolab_amc_scope_active(unit)?2:exolab_optics_active(unit)?1:0;
 if(unit && (mode!=previous_mode || (mode==2 && scope!=previous_scope)) && ml_amc_bank(mod,dt)){
  ml_audio_post(mod,unit,hf_wwise_id(mode?"somethinglurks_exolab_amc_camera_activate":
                                           "somethinglurks_exolab_amc_camera_deactivate"),
                ML_HORN_PILOT,0,NULL);
 }
 previous_scope=scope;
 previous_mode=unit?mode:0;
}

static void ml_amc_idle_pose(HfMod *mod,MlExpansionArm *arm,unsigned side,int scoped,float dt){
 if(scoped && !arm->held)return;
 HfFn_UnitSetLocalRotation rotate=hf_fn_UnitSetLocalRotation(mod);
 _Alignas(16) float pose[16],q[4];
 uint32_t node;
 if(!rotate || !exolab_rig_socket_info(mod,arm->unit,1324870272u,&node,pose))return;
 arm->charge_seconds+=dt;
 if(arm->charge_seconds>120.f)arm->charge_seconds-=120.f;
 const float phase=arm->charge_seconds+(side?.37f:0.f);
 const float yaw=scoped?0.f:.009f*sinf(1.9f*phase);
 const float pitch=scoped?0.f:.006f*sinf(2.7f*phase);
 const float *rest=ml_amc_fire[side][0][0]+3;
 const float x=sinf(pitch),z=sinf(yaw),w=cosf(pitch)*cosf(yaw);
 q[0]=w*rest[0]+x*rest[3]-z*rest[1];
 q[1]=w*rest[1]-x*rest[2]+z*rest[0];
 q[2]=w*rest[2]+x*rest[1]+z*rest[3];
 q[3]=w*rest[3]-x*rest[0]-z*rest[2];
 rotate(arm->unit,(int32_t)node,q);
 arm->held=!scoped;
}

static void ml_amc_tick(HfMod *mod,const MlSnapshot *s,MlExpansionArm *arm,unsigned side,const void *owner,
                        HfWeaponManager *weapons,HfFn_MagazineRounds rounds,int edge,float dt){
 ml_amc_bank(mod,dt);
 const int count=rounds(weapons,arm->entity);
 if(count<0 || count>4)return;
 if(arm->last_rounds>=0 && count<arm->last_rounds){
  arm->strike_remaining=.50f;
  ml_amc_sound(mod,arm,s->unit,0);
  ml_piledriver_send(mod,s->entity,arm->entity,side,ML_PILE_FIRE,0);
 }
 arm->last_rounds=count;
 if(arm->strike_remaining>0.f){
  arm->strike_remaining-=dt;
  ml_amc_pose(mod,arm,side,0,.5f-arm->strike_remaining);
  if(arm->strike_remaining>0.f)return;
 }
 const int reloading=arm->reload_remaining>0.f;
 if(!reloading){
  const float passive=ml_runtime_passives(s->entity,s->unit).reload_mul;
  arm->reload_tier=passive<.60f?2u:passive<.85f?1u:0u;
 }
 const float scale=ml_piledriver_reload_scale[arm->reload_tier];
 ml_expansion_howitzer_reload(mod,arm,owner,weapons,rounds,edge,dt,scale);
 if(!reloading && arm->reload_remaining>0.f){
  arm->reload_voice=ml_amc_sound(mod,arm,s->unit,1);
  ml_piledriver_send(mod,s->entity,arm->entity,side,ML_PILE_RELOAD,arm->reload_tier);
 }
 if(reloading || arm->reload_remaining>0.f)
  ml_amc_pose(mod,arm,side,1,ML_AMC_RELOAD_SECONDS-arm->reload_remaining/scale);
 if(reloading && arm->reload_remaining<=0.f)arm->reload_voice=0;
 if(!reloading && !arm->reload_remaining)
  ml_amc_idle_pose(mod,arm,side,exolab_amc_scope_active(s->unit),dt);
}
#endif

