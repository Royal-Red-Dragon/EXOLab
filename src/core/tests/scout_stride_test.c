#include "../ml_reactor_rules.h"
#include "../ml_passive_rules.h"
#include "../../frames/sprint_ramp.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
int main(void){
 const MlRuntimeApi *a=mechlab_get_api(ML_RUNTIME_ABI);
 MlFrameSpec f={sizeof f,100,100,0,12.5f,1.5f,12.5f,1.25f,0,2.5f,.5f,ML_FEATURE_SPRINT|ML_FEATURE_JETS};
 assert(a && a->bind(5,6,&f));
 unsigned dirs[]={1,2,4,8,5,9,6,10};
 for(int reactor=0;reactor<2;reactor++){
  if(reactor)ml_runtime_reactor(5,6,ml_reactor_rule("somethinglurks.reactor.speed-of-liberty"));
  for(int omni=0;omni<2;omni++)for(int mod=0;mod<3;mod++){
   MlModifier m={0};m.size=sizeof m;m.flags=omni?ML_MOD_OMNI_SPRINT:0;
   m.walk_speed_mul=mod==1?.9f:1.f;m.sprint_speed_mul=mod==1?.9f:mod==2?1.35f:1.f;
   assert(a->set_modifier(5,6,1,&m));
   for(int i=0;i<8;i++){
    MlSnapshot s={.size=sizeof s};
    assert(a->set_inputs(5,6,dirs[i]|ML_INPUT_SPRINT));
    assert(a->get_snapshot(5,6,&s));
    assert(!!(s.flags&ML_FLAG_SPRINTING)==(omni||i==0));
    float w=exolab_gait_clamp_divisor(4.f/s.walk_speed_mul),r=exolab_gait_clamp_divisor(4.f/s.sprint_speed_mul);
    for(int j=0;j<=100;j++){
     float t=j*.01f,b=exolab_stride(t),v=20.f/exolab_sprint_divisor(w,r,t);
     float expected=(reactor?1.25f:1.f)*(5.f*m.walk_speed_mul*(1-b)+12.5f*m.sprint_speed_mul*b);
     assert(fabsf(expected-v)<.001f);
     for(int bound=0;bound<2;bound++){
      float cadence=exolab_sc8_divisor(exolab_sprint_divisor(w,r,t),bound);
      float ground=20.f*(bound?1.46f:1.f)/cadence;
      assert(fabsf(expected-ground)<.001f);
     }
    }
    assert(a->set_inputs(5,6,dirs[i]|ML_INPUT_SPRINT|ML_INPUT_JETS_ACTIVE));
    assert(a->get_snapshot(5,6,&s)&&!(s.flags&ML_FLAG_SPRINTING));
   }
  }
 }
 puts("PASS 96 direction and loadout combinations x 101 blend samples and jet suppression");
}
