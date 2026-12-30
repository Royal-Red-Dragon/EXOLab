#pragma once
#include "ml_hsg_poses.h"
static void hsg_pose(HfMod *mod,const MlExpansionArm *arm,unsigned side,float seconds){
 HfFn_UnitSetLocalPosition position=hf_fn_UnitSetLocalPosition(mod);
 HfFn_UnitSetLocalRotation rotation=hf_fn_UnitSetLocalRotation(mod);
 if(!position || !rotation || side>1 || !arm->unit)return;
 const float (*poses)[3][7]=hsg_reload[side];
 float frame=seconds>0.f?seconds*48.f:0.f;
 if(frame>168.f)frame=168.f;
 const unsigned first=(unsigned)frame,next=first<168?first+1:first;
 const float fraction=frame-(float)first;
 const uint32_t hashes[]={3465990157u,1988351132u,1019252620u};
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

static int hsg_bank(HfMod *mod,float dt){
 static int attempted,ready;
 if(attempted)return ready;
 if(!ml_warhorn_prepare(mod,dt) || !ml_horn_load_bank || !g_sfx_root[0])return 0;
 attempted=1;
 static _Alignas(16) char bytes[2*1024*1024];
 char path[ML_PATH];
 ml_copy(path,sizeof path,g_sfx_root);
 ml_cat(path,sizeof path,"exolab_canister.bnk");
 const int size=ml_read_file(path,bytes,sizeof bytes);
 uint32_t id=0;
 ready=size>=8 && !__builtin_memcmp(bytes,"BKHD",4) && ml_horn_load_bank(bytes,(uint32_t)size,&id)==1;
 HF_API(mod)->log(mod,"EXOLAB HSG: audio bank ready=%d id=%u",ready,id);
 return ready;
}

static uint32_t hsg_sound(HfMod *mod,const MlExpansionArm *arm,uint32_t hull,int reload){
 if(!hsg_bank(mod,0.f))return 0;
 static const char *const cues[]={
  "somethinglurks_exolab_canister_reload","somethinglurks_exolab_canister_reload_fast",
  "somethinglurks_exolab_canister_reload_double"
 };
 const uint32_t event=hf_wwise_id(reload==2?"somethinglurks_exolab_canister_mode_switch":reload?cues[arm->reload_tier]:"somethinglurks_exolab_canister_fire");
 uint32_t voice=ml_audio_post(mod,arm->unit,event,ML_HORN_ROOT,0,NULL);
 return voice?voice:ml_audio_post(mod,hull,event,ML_HORN_ROOT,0,NULL);
}

/* Engines which cache the first fire node still read its live pose.
   Only move that effect socket, never a barrel or the other two sockets. */
static void hsg_flash_socket(HfMod *mod,MlExpansionArm *a,unsigned barrel){
 if(!a->unit || barrel>2 || (!barrel && !a->socket_cached))return;
 HfFn_UnitSetLocalPosition set=hf_fn_UnitSetLocalPosition(mod);
 HfFn_UnitLocalPosition get=hf_fn_UnitLocalPosition(mod);
 _Alignas(16) float base[16],parent[16],target[16],out[4]={0};
 uint32_t index;
 if(!get || !set || !exolab_rig_socket_info(mod,a->unit,hsg_node(0),&index,base))return;
 if(!a->socket_cached){
  const float *start=get(a->unit,(int32_t)index);
  if(!start || HF_API(mod)->read((uintptr_t)start,a->socket_rest,12))return;
  a->socket_cached=1;
 }
 if(!barrel){
  __builtin_memcpy(out,a->socket_rest,12);
  set(a->unit,(int32_t)index,out);a->socket_cached=0;
  return;
 }
 if(!exolab_rig_socket_pose(mod,a->unit,2255276308u,parent) ||
    !exolab_rig_socket_pose(mod,a->unit,hsg_node(barrel),target))return;
 for(unsigned i=0;i<3;i++){
  const float *axis=parent+4*i;
  float n=0;
  for(unsigned j=0;j<3;j++){
   n+=axis[j]*axis[j];
   out[i]+=(target[12+j]-parent[12+j])*axis[j];
  }
  if(!(n>.01f && n<100.f))return;
  out[i]/=n;
  if(!(out[i]>-6.f && out[i]<6.f))return;
 }
 set(a->unit,(int32_t)index,out);
}
