#include <assert.h>
#include "../../frames/sprint_ramp.h"

static int near(float a,float b){
 float difference=a-b;
 return difference>-.001f && difference<.001f;
}

static void check_ramp(float walk,float sprint,float seconds,unsigned fps){
 float progress=0.f,previous=walk;
 unsigned steps=(unsigned)(seconds*(float)fps+.5f);
 for(unsigned i=0;i<steps;i++){
  progress=exolab_sprint_progress(progress,1.f/(float)fps,seconds);
  float divisor=exolab_sprint_divisor(walk,sprint,progress);
  assert(divisor<=previous && divisor>=sprint);
  previous=divisor;
 }
 assert(near(progress,1.f) && near(previous,sprint));
 assert(exolab_sprint_progress(progress,1.f/(float)fps,seconds)==1.f);
}

static void check_deceleration(float seconds){
 const float walk=10.f,sprint=20.f/6.f;
 float progress=1.f,previous=sprint;
 for(unsigned step=0;step<16;step++){
  progress=exolab_sprint_progress(progress,-seconds/16.f,seconds);
  float divisor=exolab_sprint_divisor(walk,sprint,progress);
  assert(divisor>=previous && divisor<=walk);
  previous=divisor;
 }
 assert(progress==0.f && previous==walk);
 assert(exolab_sprint_progress(progress,-1.f/60.f,seconds)==0.f);
}

int main(void){
 assert(exolab_sprint_divisor(10.f,20.f/6.f,0.f)==10.f);
 assert(near(20.f/exolab_sprint_divisor(10.f,20.f/6.f,.5f),4.f));
 assert(exolab_sprint_divisor(10.f,20.f/6.f,1.f)==20.f/6.f);
 check_ramp(20.f/7.5f,20.f/12.5f,.45f,60);
 check_ramp(20.f/5.f,20.f/10.f,.75f,60);
 check_ramp(20.f/2.f,20.f/6.f,1.5f,30);
 check_ramp(20.f/2.f,20.f/6.f,1.5f,120);
 check_deceleration(.22f);
 check_deceleration(.30f);
 check_deceleration(.55f);
 float partial=exolab_sprint_progress(.5f,-.1f,.55f);
 assert(partial>0.f && partial<.5f);
 float resumed=exolab_sprint_progress(partial,.1f,1.5f);
 assert(resumed>partial && resumed<.5f);
 return 0;
}
