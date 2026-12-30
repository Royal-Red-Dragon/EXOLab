#pragma once
/* Tick once per pilot frame. Local axes are right, forward, up.
   Return to zero in 160 ms, with a small damped counter-pulse. */
typedef struct {float age;unsigned sides;} HsgKick;
static inline float hsg_kick_step(HsgKick *k,unsigned fired,float dt,int enabled,float zoom){
 if(!enabled){*k=(HsgKick){0};return 0;}
 if(fired){k->sides=fired;k->age=0;}
 else if(dt>0)k->age+=dt;
 if(!k->sides || k->age>=.16f){k->sides=0;return 0;}
 float t=k->age/.16f,tail=1.f-t;
 float pulse=tail*tail*(1.f-3.8f*t);
 return pulse*(k->sides==3?1.25f:1.f)/(zoom>1.f?zoom:1.f);
}
static inline void hsg_camera_pose(const float src[16],float dst[16],float pulse){
 __builtin_memcpy(dst,src,16*sizeof(float));
 float s=.0056f*pulse,c=__builtin_sqrtf(1.f-s*s);
 for(unsigned j=0;j<3;j++){
  dst[4+j]=c*src[4+j]+s*src[8+j];
  dst[8+j]=c*src[8+j]-s*src[4+j];
  dst[12+j]=src[12+j]-.04f*pulse*src[4+j];
 }
}
