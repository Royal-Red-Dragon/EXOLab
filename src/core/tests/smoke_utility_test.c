/* MKS-9 smoke fan: first accepted burst spends one salvo, then 3 delayed
 * bursts. Verify angular positions, ordering, blocking, timeouts and refill. */
#include <assert.h>
#include <stdio.h>
#include "../ml_smoke_utility.h"
static void step_frames(MlSmokeUtility*s,int n){
 for(int i=0;i<n;i++)ml_smoke_step(s,101,9001,1,1,0,.016f);
}
int main(void){
 MlSmokeUtility s={0};
 /* v0.13.11 showed the uncorrected heading 150 degrees CCW from true
  * chassis forward. Verify the -150 degree calibration for two headings. */
 float lv[3]={0.f,0.f,2.f},rv[3]={-0.8660254f,0.5f,2.f},f[2]={0};
 assert(ml_smoke_mount_facing(lv,rv,f));
 assert(f[0]>-0.001f&&f[0]<0.001f&&f[1]>.999f); /* actual +Y */
 rv[0]=0.5f;rv[1]=0.8660254f;
 assert(ml_smoke_mount_facing(lv,rv,f));
 assert(f[0]>.999f&&f[1]>-0.001f&&f[1]<0.001f); /* actual +X */
 /* The original uncalibrated +Y source must now point diagonally back-left. */
 rv[0]=2.f;rv[1]=0.f;
 assert(ml_smoke_mount_facing(lv,rv,f));
 assert(f[0]>.499f&&f[0]<.501f&&f[1]<-.865f&&f[1]>-.867f);
 /* Root-only fallback remains usable when mounts cannot be resolved. */
 MlSmokeUtility fallback={0};
 float fr[3]={4.f,8.f,-1.f},fz[2]={0.f,0.f},fp[3];
 ml_smoke_anchor(&fallback,fr,fz);
 ml_smoke_burst_position(&fallback,0,fp);
 assert(fp[0]==4.f&&fp[1]==8.f&&fp[2]==.5f);
 assert(!ml_smoke_mount_facing(lv,lv,f));
 rv[0]=100.f;assert(!ml_smoke_mount_facing(lv,rv,f));
 assert(ml_smoke_step(&s,101,9001,1,1,0,.016f)==0);
 assert(s.charges==50);
 assert(ml_smoke_step(&s,101,9001,1,1,1,.016f)==1);
 assert(s.burst_index==0 && s.active);
 ml_smoke_wait(&s);
 assert(ml_smoke_step(&s,101,9001,1,1,1,.016f)==0);
 assert(s.charges==50);
 for(int i=0;i<16;i++)ml_smoke_step(&s,101,9001,1,1,1,.016f);
 assert(ml_smoke_step(&s,101,9001,1,1,1,.016f)==1);
 float root[3]={10.f,20.f,0.f},forward[2]={0.f,1.f};
 ml_smoke_anchor(&s,root,forward);
 float pos[3];ml_smoke_burst_position(&s,0,pos);
 assert(pos[0]==5.5f && pos[1]==24.3f && pos[2]==1.5f);
 ml_smoke_accept(&s);
 assert(s.charges==49 && s.burst_index==1 && s.cooldown>11.f);
 assert(ml_smoke_step(&s,101,9001,1,1,1,.016f)==0);
 step_frames(&s,8);assert(ml_smoke_step(&s,101,9001,1,1,1,.016f)==1);
 ml_smoke_burst_position(&s,1,pos);assert(pos[0]==8.5f && pos[1]==25.8f);
 ml_smoke_accept(&s);assert(s.charges==49 && s.burst_index==2);
 step_frames(&s,8);assert(ml_smoke_step(&s,101,9001,1,1,0,.016f)==1);
 ml_smoke_burst_position(&s,2,pos);assert(pos[0]==11.5f && pos[1]==25.8f);
 ml_smoke_accept(&s);
 step_frames(&s,8);assert(ml_smoke_step(&s,101,9001,1,1,0,.016f)==1);
 ml_smoke_burst_position(&s,3,pos);assert(pos[0]==14.5f && pos[1]==24.3f);
 ml_smoke_accept(&s);assert(s.charges==49 && !s.active);
 assert(ml_smoke_step(&s,101,9001,1,1,1,.016f)==0); /* cooldown */
 step_frames(&s,750);assert(s.cooldown==0.f);
 assert(ml_smoke_step(&s,101,9001,1,1,1,.016f)==1);
 ml_smoke_refuse(&s);assert(s.charges==49); /* first call refusal */
 assert(ml_smoke_step(&s,101,9001,1,0,0,.016f)==0); /* paused */
 assert(ml_smoke_step(&s,202,9002,1,1,0,.016f)==0);
 assert(s.charges==50);
 /* Formation rotates with heading: when heading +X, pilot left = +Y. */
 float f2[2]={1.f,0.f};ml_smoke_anchor(&s,root,f2);
 ml_smoke_burst_position(&s,0,pos);assert(pos[0]==14.3f&&pos[1]==24.5f);
 ml_smoke_reset(&s);assert(s.charges==0&&s.unit==0);
 puts("50 salvos, four bursts, calibrated mount orientation, retry, cooldown, input edges and instance reset passed.");
}
