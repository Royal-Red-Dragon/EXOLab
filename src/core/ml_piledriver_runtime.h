#ifndef EXOLAB_PILEDRIVER_RUNTIME_H
#define EXOLAB_PILEDRIVER_RUNTIME_H
#include "ml_piledriver_poses.h"
#include "ml_piledriver_impact_fx.h"
int exolab_rig_socket_info(HfMod *,uint32_t,uint32_t,uint32_t *,float[16]);

enum { ML_PILE_IDLE, ML_PILE_FIRE, ML_PILE_RELOAD, ML_HSG_SWITCH };
#include "ml_hsg_media.h"
static const float ml_piledriver_reload_scale[]={1.f,.70f,.49f};
static const char *const ml_piledriver_reload_sound[]={
 "somethinglurks_exolab_piledriver_reload","somethinglurks_exolab_piledriver_reload_fast",
 "somethinglurks_exolab_piledriver_reload_double"
};
static const uint64_t ml_piledriver_animations[2][3]={
 {UINT64_C(0xd6139e67c39750c3),UINT64_C(0x98f55b948303a752),UINT64_C(0x20719c8eb9d4a918)},
 {UINT64_C(0xdcf8eb2fc4fb39c8),UINT64_C(0xbbd8be20004398d3),UINT64_C(0xbb64b1c80341b956)}
};

static int ml_piledriver_bank(HfMod *mod,float dt){
 static int attempted,ready;
 if(attempted)return ready;
 if(!ml_warhorn_prepare(mod,dt) || !ml_horn_load_bank || !g_sfx_root[0])return 0;
 attempted=1;
 static _Alignas(16) char bytes[3*1024*1024];
 char path[ML_PATH];
 ml_copy(path,sizeof path,g_sfx_root);
 ml_cat(path,sizeof path,"exolab_piledriver.bnk");
 const int size=ml_read_file(path,bytes,sizeof bytes);
 uint32_t bank=0;
 const int result=size>=8 && bytes[0]=='B' && bytes[1]=='K' && bytes[2]=='H' && bytes[3]=='D'?
   ml_horn_load_bank(bytes,(uint32_t)size,&bank):0;
 HF_API(mod)->log(mod,"EXOLAB PILEDRIVER: positional bank id=%u result=%d bytes=%d",bank,result,size);
 return ready=result==1;
}

static uint32_t ml_piledriver_cue(HfMod *mod,const MlExpansionArm *arm,uint32_t hull,unsigned action){
 if(!ml_piledriver_bank(mod,0.f))return 0;
 const uint32_t event=hf_wwise_id(action==ML_PILE_FIRE?"somethinglurks_exolab_piledriver_fire":
                                                      ml_piledriver_reload_sound[arm->reload_tier]);
 uint32_t voice=ml_audio_post(mod,arm->unit,event,ML_HORN_ROOT,0,NULL);
 if(!voice)voice=ml_audio_post(mod,hull,event,ML_HORN_ROOT,0,NULL);
 return voice;
}

static void ml_piledriver_stop_reload(MlExpansionArm *arm){
 if(arm->feed==MLA_HSG_FEED)hsg_flash_socket(g_mod,arm,0);
 if(arm->feed==MLA_HSG_FEED && arm->reload_remaining>0)hsg_pose(g_mod,arm,arm->hsg_side,0);
 if(arm->reload_voice && ml_horn_stop_playing)ml_horn_stop_playing(arm->reload_voice,0,4);
 arm->reload_voice=0;
}

static void ml_expansion_clear_arms(void){
 for(unsigned i=0;i<2;i++)ml_piledriver_stop_reload(&ml_expansion_arms[i]);
 __builtin_memset(ml_expansion_arms,0,sizeof ml_expansion_arms);
}


static void ml_piledriver_pose(HfMod *mod,const MlExpansionArm *arm,unsigned side,unsigned phase,float elapsed){
 const HfApi *api=HF_API(mod);
 HfFn_UnitSetLocalPosition position=hf_fn_UnitSetLocalPosition(mod);
 HfFn_UnitSetLocalRotation rotate=hf_fn_UnitSetLocalRotation(mod);
 if(!position)return;
 const MlPiledriverPose *poses=phase==ML_PILE_RELOAD?ml_piledriver_reload_poses[side]:ml_piledriver_fire_poses[side];
 const unsigned end=phase==ML_PILE_RELOAD?168u:2u;
 float frame=elapsed*24.f;
 if(frame<0.f)frame=0.f;
 if(frame>(float)end)frame=(float)end;
 const unsigned first=(unsigned)frame,second=first<end?first+1:first;
 const float mix=frame-(float)first;
 const char *const names[]={"exolab_pile_tip","exolab_piledriver_firing_pin","elevation_01"};
 for(unsigned i=0;i<(phase==ML_PILE_RELOAD?3u:2u);i++){
  _Alignas(16) float pose[16],value[4]={0};
  const uint32_t socket=(uint32_t)(api->resource_hash(names[i])>>32);
  uint32_t node;
  if(!exolab_rig_socket_info(mod,arm->unit,socket,&node,pose))continue;
  const float *a=i==0?poses[first].tip:i==1?poses[first].pin:poses[first].elevation;
  const float *b=i==0?poses[second].tip:i==1?poses[second].pin:poses[second].elevation;
  if(i<2){
   for(unsigned axis=0;axis<3;axis++)value[axis]=a[axis]+mix*(b[axis]-a[axis]);
   position(arm->unit,(int32_t)node,value);
  }else if(rotate){
   float dot=0.f,length2=0.f;
   for(unsigned axis=0;axis<4;axis++)dot+=a[axis]*b[axis];
   for(unsigned axis=0;axis<4;axis++){
    value[axis]=a[axis]+mix*((dot<0.f?-b[axis]:b[axis])-a[axis]);
    length2+=value[axis]*value[axis];
   }
   if(length2>.1f){
    const float inv=1.f/__builtin_sqrtf(length2);
    for(unsigned axis=0;axis<4;axis++)value[axis]*=inv;
    rotate(arm->unit,(int32_t)node,value);
   }
  }
 }
}

static void ml_piledriver_clip(HfMod *mod,MlExpansionArm *arm,unsigned side,unsigned action){
 const uint64_t clip=ml_piledriver_animations[side][action];
 HfFn_UnitCrossfadeAnimation play=hf_fn_UnitCrossfadeAnimation(mod);
 HfFn_UnitHasAnimationBlender blender=hf_fn_UnitHasAnimationBlender(mod);
 HfFn_CanGetResource available=hf_fn_CanGetResource(mod);
 const int result=!(action==ML_PILE_RELOAD && arm->reload_tier) && play && blender && blender(arm->unit)==1 && available &&
   available(UINT64_C(0x931e336d7646cc26),clip)==1?play(arm->unit,clip,4,0.f,0,1):-1;
 arm->sampled_pose=result<0;
 if(arm->sampled_pose)ml_piledriver_pose(mod,arm,side,action,0.f);
 HF_API(mod)->log(mod,"EXOLAB PILEDRIVER: weapon=%u action=%u clip=%d",arm->entity,action,result);
}

static void ml_piledriver_contact(HfMod *mod,const MlSnapshot *s,const uint32_t children[5],
                                 const MlExpansionArm *arm,unsigned side,uint64_t creditor,uint32_t owner){
 const HfApi *api=HF_API(mod);
 if(!ml_piledriver_ready || ml_coop_role==HF_SESSION_JOINER)return;
 const HfFn_RequestExplosion request=hf_fn_RequestExplosion(mod);
 HfExplosionQueue *queue=hf_global_ExplosionQueue(mod);
 uint32_t queued=0;
 if(!request || !queue || api->read((uintptr_t)&queue->count,&queued,sizeof queued) || queued>=256u){
  api->log(mod,"EXOLAB PILEDRIVER: explosion queue unavailable weapon=%u",arm->entity);
  return;
 }
 float impact[16],elevation[16];
 const uint32_t point=(uint32_t)(api->resource_hash("exolab_pile_impact_point")>>32);
 const uint32_t pivot=(uint32_t)(api->resource_hash("elevation_01")>>32);
 if(!exolab_rig_socket_pose(mod,arm->unit,point,impact) ||
    !exolab_rig_socket_pose(mod,arm->unit,pivot,elevation)){
  api->log(mod,"EXOLAB PILEDRIVER: contact socket unavailable weapon=%u",arm->entity);
  return;
 }
 const float stroke=2.49f,reach=.85f;
 float direction[3],origin[3],hit[3],center[3],length2=0.f;
 for(unsigned i=0;i<3;i++){
  direction[i]=impact[12+i]-elevation[12+i];
  length2+=direction[i]*direction[i];
 }
 if(!(length2>.1f && length2<100.f))return;
 const float inv=1.f/__builtin_sqrtf(length2);
 for(unsigned i=0;i<3;i++){
  direction[i]*=inv;
  origin[i]=impact[12+i]-stroke*direction[i];
  center[i]=impact[12+i]+reach*direction[i];
 }
 uint32_t own[5]={s->unit,arm->unit,0,0,0};
 MlCombatOwner other;
 if(ml_combat_owner(mod,children[1-side],&other))own[2]=other.unit;
 exolab_entity_unit(mod,owner,UINT64_C(0x4d1c334d294dfa97),&own[3]);
 uint32_t target=0;
 const int contact=exolab_reticle_hit_unit(mod,origin,direction,stroke+reach,own,hit,NULL,&target);
 if(contact<0){
  api->log(mod,"EXOLAB PILEDRIVER: weapon=%u strike query=%d",arm->entity,contact);
  return;
 }
 if(contact==1){
  /* Keep the damage on the near side of a surface and the contact effect at the surface. */
  for(unsigned i=0;i<3;i++)center[i]=hit[i]-.07f*direction[i];
 }
 /* The checked wrapper requires a catalogue package. The private dummy
    burst has none, but its validated settings row is present in the engine. */
 const float down[3]={0.f,0.f,-1.f};
 const float ground_origin[3]={center[0],center[1],center[2]+.30f};
 const int surface=contact==1 || exolab_reticle_hit_unit(mod,ground_origin,down,1.65f,own,hit,NULL,NULL)==1;
 /* Register before submitting the burst so confirmed enemy damage can also trigger the flash. */
 ml_piledriver_flash_begin(mod,arm->entity,s->entity,children[1-side],owner,center,surface?hit:NULL);
 request(queue,center,ml_piledriver_impact,arm->entity,owner,creditor,0,0,1,0,0,0,0,0,0);
 api->log(mod,"EXOLAB PILEDRIVER: queued damage type=%u weapon=%u center=(%.2f,%.2f,%.2f) contact=%d target_unit=%u surface=%d",
             ml_piledriver_impact,arm->entity,center[0],center[1],center[2],contact,target,surface);
}

static void ml_amc_pose(HfMod*,const MlExpansionArm*,unsigned,int,float);
static uint32_t ml_amc_sound(HfMod*,const MlExpansionArm*,uint32_t,int);
#include "ml_piledriver_coop.h"

static int ml_piledriver_strike_tick(HfMod *mod,const MlSnapshot *s,const uint32_t children[5],
                                    MlExpansionArm *arm,unsigned side,int count,float elapsed){
 if(count<0 || count>1)return 1;
 if(arm->last_rounds<0)ml_piledriver_clip(mod,arm,side,count?ML_PILE_IDLE:ML_PILE_FIRE);
 if(arm->sampled_pose && arm->strike_remaining<=0.f && !arm->reload_remaining && !count &&
    arm->last_rounds!=1)ml_piledriver_pose(mod,arm,side,ML_PILE_FIRE,ML_PILEDRIVER_FIRE_SECONDS);
 if(arm->last_rounds==1 && count==0){
  ml_piledriver_clip(mod,arm,side,ML_PILE_FIRE);
  ml_piledriver_cue(mod,arm,s->unit,ML_PILE_FIRE);
  ml_piledriver_send(mod,s->entity,arm->entity,side,ML_PILE_FIRE,0);
  arm->strike_remaining=ML_PILEDRIVER_FIRE_SECONDS;
  arm->last_rounds=count;
  return 1;
 }
 arm->last_rounds=count;
 if(arm->strike_remaining<=0.f)return 0;
 arm->strike_remaining-=elapsed;
 if(arm->sampled_pose)ml_piledriver_pose(mod,arm,side,ML_PILE_FIRE,
                                       ML_PILEDRIVER_FIRE_SECONDS-arm->strike_remaining);
 if(arm->strike_remaining<=0.f && ml_coop_role!=HF_SESSION_JOINER){
  uint64_t creditor=0;
  const HfLocalUser *user=hf_global_LocalUser(mod);
  if(ml_coop_role==HF_SESSION_HOST && user)
   HF_API(mod)->read((uintptr_t)&user->host_peer,&creditor,sizeof creditor);
  ml_piledriver_contact(mod,s,children,arm,side,creditor,ml_horn_avatar?ml_horn_avatar:s->entity);
 }
 return 1;
}
#endif

