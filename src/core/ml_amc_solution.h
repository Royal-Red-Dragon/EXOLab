#pragma once
#include <stdint.h>
enum { AMC_UNKNOWN, AMC_TRACKING, AMC_ALIGNED, AMC_BLOCKED, AMC_NEAR };
static float amc_dot3(const float *a,const float *b){
 return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
/* Convergence only inside 2.5 degrees. A target behind the muzzle cannot qualify. */
static int amc_converge(float pose[16],const float target[3],float *travel){
 float f[3];
 for(unsigned i=0;i<3;i++)f[i]=target[i]-pose[12+i];
 float len=__builtin_sqrtf(amc_dot3(f,f));
 if(!(len>.1f && len<600.f))return 0;
 *travel=len;
 for(unsigned i=0;i<3;i++)f[i]/=len;
 if(!(amc_dot3(f,pose+4)>=.99904822f))return 0;
 float horizontal=__builtin_sqrtf(f[0]*f[0]+f[1]*f[1]);
 if(!(horizontal>.001f))return 0;
 pose[0]=f[1]/horizontal;pose[1]=-f[0]/horizontal;pose[2]=0;
 for(unsigned i=0;i<3;i++)pose[4+i]=f[i];
 pose[8]=pose[1]*f[2];pose[9]=-pose[0]*f[2];pose[10]=horizontal;
 return 1;
}
static int amc_path_status(int aligned,int hit,float distance,float travel){
 if(hit<0)return AMC_UNKNOWN;
 if(hit && ((aligned && distance+.75f<travel) || (!aligned && distance<12.f)))return AMC_BLOCKED;
 if(hit && distance<12.f)return AMC_NEAR;
 return aligned?AMC_ALIGNED:AMC_TRACKING;
}
