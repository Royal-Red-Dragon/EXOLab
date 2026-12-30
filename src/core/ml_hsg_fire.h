#pragma once
#include "ml_hsg_shot.h"
static int hsg_local_state(uint32_t weapon,uint32_t unit,unsigned *mode,unsigned *shot);

static unsigned hsg_trace;
float sinf(float);float cosf(float);
static int hsg_pattern(uint32_t type,const uint8_t *transform,float out[16]){
 HsgShot *s=hsg_current;
 if(!s || !transform || type!=hsg_round[s->mode])return 0;
 unsigned idx=s->seen,n=hsg_count(s->mode);
 if(idx>=n)return 0;
 if(idx==0){
  __builtin_memcpy(s->basis,transform,sizeof s->basis);
  /* Keep the pellet basis facing down the barrel even
     if native fire builds the transform from a reversed socket. */
  float dot=0.f;
  for(int i=0;i<3;i++)dot+=s->basis[4+i]*s->forward[i];
  if(!(dot>.85f || dot<-.85f))return 0;
  if(dot<-.5f)for(int i=0;i<3;i++){
   s->basis[i]=-s->basis[i];
   s->basis[4+i]=-s->basis[4+i];
  }
 }
 const float *b=s->basis;
 float radius=hsg_radius(s->mode)*__builtin_sqrtf((idx+.5f)/n);
 float angle=2.39996323f*idx+2.0943951f*s->barrel;
 float dx=radius*cosf(angle),dy=radius*sinf(angle);
 float r2=0,f2=0;
 for(int i=0;i<3;i++){
  out[4+i]=b[4+i]+dx*b[i]+dy*b[8+i];
  out[i]=b[i]-dx*b[4+i];
  r2+=out[i]*out[i];f2+=out[4+i]*out[4+i];
  out[12+i]=s->have_origin?s->origin[i]:b[12+i];
 }
 if(!(r2>.5f && r2<2 && f2>.5f && f2<2))return 0;
 float ri=1.f/__builtin_sqrtf(r2),fi=1.f/__builtin_sqrtf(f2);
 for(int i=0;i<3;i++){out[i]*=ri;out[4+i]*=fi;}
 out[8]=out[1]*out[6]-out[2]*out[5];out[9]=out[2]*out[4]-out[0]*out[6];out[10]=out[0]*out[5]-out[1]*out[4];
 out[3]=out[7]=out[11]=0;out[15]=1;
 s->seen++;
 return 1;
}
static void hsg_dispatch(HfFn_ProjectileFire next,uint32_t unit,void *manager,uint32_t weapon,uint8_t r8,uint64_t r9,
 uint32_t s5,uint32_t type,uint64_t s7,uint32_t s8,float s9,float s10,float s11){
 HsgShot shot={.weapon=weapon,.unit=unit,.mode=type==hsg_round[1]};
 int local=hsg_local_state(weapon,unit,&shot.mode,&shot.barrel);
 if(local<0)return;
 static struct {uint32_t unit,weapon,index;} remote[64];
 unsigned slot=weapon%64;
 if(!local){
  if(remote[slot].unit!=unit || remote[slot].weapon!=weapon){
   remote[slot].unit=unit;remote[slot].weapon=weapon;remote[slot].index=0;
  }
  shot.barrel=remote[slot].index;
 }
 uint32_t node=hsg_node(shot.barrel);
 _Alignas(16) float muzzle[16];
 const uint32_t barrels[]={2255276308u,1499100129u,1283145217u};
 _Alignas(16) float base_pose[16];
 if(!exolab_rig_socket_pose(g_mod,unit,barrels[shot.barrel%3],base_pose) ||
    !exolab_rig_socket_pose(g_mod,unit,node,muzzle))return;
 if(!hsg_bore(base_pose,muzzle,shot.origin,shot.forward)){
  if(hsg_trace++<36)HF_API(g_mod)->log(g_mod,"EXOLAB HSG: blocked invalid muzzle weapon=%u barrel=%u",weapon,shot.barrel+1);
  return;
 }
 shot.have_origin=1;
 const HfApi *api=HF_API(g_mod);
 MlCombatOwner id;
 void *desc=(void*)ml_combat_owner(g_mod,weapon,&id);
 HfFn_ProjectileWeaponRecord get=hf_fn_ProjectileWeaponRecord(g_mod);
 HfProjectileWeapon *record=desc && get && id.unit==unit?get(desc):NULL;
 uint32_t base=0,before=0;
 /* Limit the native muzzle effect selection to this synchronous shot and the private record. */
 int swapped=shot.have_origin && record && api->write_u32_if &&
  !api->read((uintptr_t)&record->projectile,&base,4) && base==hsg_round[0] &&
  !api->read((uintptr_t)&record->fire_node,&before,4) && before==hsg_node(0) && node!=before &&
  !api->write_u32_if(g_mod,(uintptr_t)&record->fire_node,before,node);
 HsgShot *prev=hsg_current;
 hsg_current=&shot;
 next(manager,weapon,r8,r9,s5,hsg_round[shot.mode],s7,s8,s9,s10,s11);
 hsg_current=prev;
 if(swapped)api->write_u32_if(g_mod,(uintptr_t)&record->fire_node,node,before);
 if(!local && shot.seen)remote[slot].index=(shot.barrel+1)%3;
 if(hsg_trace++<36)api->log(g_mod,"EXOLAB HSG: weapon=%u mode=%u barrel=%u socket=%d flash_node=%d pellets=%u/%u native_calls=%u blocked_backblasts=%u",
  weapon,shot.mode,shot.barrel+1,shot.have_origin,swapped || !shot.barrel,shot.seen,hsg_count(shot.mode),shot.calls,shot.backblasts);
}
