/* EXOLab v0.13.12 â€” MKS-9 smoke fan controller.
 * Four separately accepted G-3 smoke effects make ONE activation. The first
 * successful effect consumes one of 50 salvos; the 12s cooldown begins then.
 * Subsequent effects are separated by 0.12s. No other arm/fire controls touched.
 * All game API calls live in mechlab.c on the native game thread.
 */
#ifndef ML_SMOKE_UTILITY_H
#define ML_SMOKE_UTILITY_H
#include <stdint.h>
#define ML_SMOKE_UTILITY_ID "somethinglurks.utility.smoke-launchers"
#define ML_SMOKE_AMMO 50u
#define ML_SMOKE_BURST_COUNT 4u
#define ML_SMOKE_BURST_INTERVAL .12f
#define ML_SMOKE_RECHARGE_SECONDS 12.f
#define ML_SMOKE_TIMEOUT_SECONDS 6.f

typedef struct MlSmokeUtility {
 uint32_t entity,unit,charges,maximum,prev_down;
 uint32_t active,burst_index,anchor_valid,model_pattern;
 float cooldown,pending_age,retry_delay,burst_gap;
 float origin[3],forward[2],right[2],spread_points[4][3];
} MlSmokeUtility;
static void ml_smoke_reset(MlSmokeUtility*s){*s=(MlSmokeUtility){0};}
static void ml_smoke_abort(MlSmokeUtility*s){
 s->active=0;s->burst_index=0;s->anchor_valid=0;
 s->pending_age=0.f;s->retry_delay=0.f;s->burst_gap=0.f;
}
static void ml_smoke_bind(MlSmokeUtility *s,uint32_t entity,uint32_t unit,uint32_t capacity){
 if(s->entity==entity && s->unit==unit)return;
 s->entity=entity;s->unit=unit;s->charges=s->maximum=capacity;
 ml_smoke_abort(s);s->cooldown=0.f;
}
static int ml_smoke_step(MlSmokeUtility*s,uint32_t entity,uint32_t unit,
                         int equipped,int allowed,int down,float dt){
 int edge=down&&!s->prev_down;
 s->prev_down=down?1u:0u;
 if(!equipped||!entity||!unit||!allowed){ml_smoke_abort(s);return 0;}
 ml_smoke_bind(s,entity,unit,ML_SMOKE_AMMO);
 if(dt>0.f&&dt<=.3f){
  if(s->cooldown>0.f){s->cooldown-=dt;if(s->cooldown<0.f)s->cooldown=0.f;}
  if(s->active){
   if(s->retry_delay>0.f){
    s->retry_delay-=dt;
    s->pending_age+=dt;
    if(s->pending_age>=ML_SMOKE_TIMEOUT_SECONDS){ml_smoke_abort(s);return 0;}
    if(s->retry_delay>0.f)return 0;
   }
   if(s->burst_gap>0.f){s->burst_gap-=dt;if(s->burst_gap>0.f)return 0;}
  }
 }
 if(s->active)return 1;
 if(edge&&s->charges&&s->cooldown<=0.f){
  s->active=1;s->burst_index=0;s->anchor_valid=0;
  s->pending_age=0.f;s->retry_delay=0.f;s->burst_gap=0.f;
  return 1;
 }
 return 0;
}
/* The mount-pair normal alone is NOT the chassis-forward vector on this
 * Patriot-derived rig. In-game v0.13.11 salvos were reliably 150 degrees
 * counter-clockwise from visual forward. Apply the matching -150 degree
 * (clockwise) calibration in the horizontal plane. This is empirical and
 * should be checked on Scout and Soldier; it is NOT an engine pose API.
 * Stingray is Z-up and we deliberately don't call unmapped pose functions.
 * Reject degenerate mount pairs as before. */
#define ML_SMOKE_MOUNT_COS_NEG150 (-0.8660254037844386f)
#define ML_SMOKE_MOUNT_SIN_NEG150 (-0.5f)
static int ml_smoke_mount_facing(const float left[3],const float right[3],float facing[2]){
 float rx=right[0]-left[0],ry=right[1]-left[1];
 float d2=rx*rx+ry*ry;
 if(!(d2>.09f&&d2<225.f))return 0;
 float inv=1.f/__builtin_sqrtf(d2);
 float raw_fx=-ry*inv,raw_fy=rx*inv;
 facing[0]=raw_fx*ML_SMOKE_MOUNT_COS_NEG150 - raw_fy*ML_SMOKE_MOUNT_SIN_NEG150;
 facing[1]=raw_fx*ML_SMOKE_MOUNT_SIN_NEG150 + raw_fy*ML_SMOKE_MOUNT_COS_NEG150;
 return facing[0]==facing[0]&&facing[1]==facing[1];
}
static void ml_smoke_anchor(MlSmokeUtility*s,const float root[3],const float forward[2]){
 s->origin[0]=root[0];s->origin[1]=root[1];s->origin[2]=root[2];
 s->forward[0]=forward[0];s->forward[1]=forward[1];
 /* Local +X is pilot right, local +Y pilot forward. */
 s->right[0]=forward[1];s->right[1]=-forward[0];
 s->model_pattern=0;
 s->anchor_valid=1;
}
static void ml_smoke_burst_position(const MlSmokeUtility*s,uint32_t index,float out[3]){
 /* A shallow fan ahead of the mech. Index 0 is far left. The entire
  * pattern is anchored to the pose at trigger, not repeated on each tick. */
 static const float lateral[4]={-4.5f,-1.5f,1.5f,4.5f};
 static const float ahead[4]={4.3f,5.8f,5.8f,4.3f};
 uint32_t i=index<4u?index:3u;
 if(s->model_pattern){
  for(unsigned axis=0;axis<3;axis++)out[axis]=s->spread_points[i][axis];
  return;
 }
 out[0]=s->origin[0]+s->right[0]*lateral[i]+s->forward[0]*ahead[i];
 out[1]=s->origin[1]+s->right[1]*lateral[i]+s->forward[1]*ahead[i];
 out[2]=s->origin[2]+1.5f;
}
static void ml_smoke_accept(MlSmokeUtility*s){
 if(!s->active)return;
 if(!s->burst_index){
  if(s->charges)s->charges--;
  s->cooldown=ML_SMOKE_RECHARGE_SECONDS;
 }
 s->burst_index++;
 s->pending_age=0.f;s->retry_delay=0.f;
 if(s->burst_index>=ML_SMOKE_BURST_COUNT){ml_smoke_abort(s);return;}
 s->burst_gap=ML_SMOKE_BURST_INTERVAL;
}
static void ml_smoke_wait(MlSmokeUtility*s){
 s->retry_delay=.25f;
}
static void ml_smoke_refuse(MlSmokeUtility*s){ml_smoke_abort(s);}
#endif
