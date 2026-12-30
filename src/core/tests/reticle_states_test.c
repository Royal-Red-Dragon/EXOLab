#include <assert.h>
#include "ml_reticle_rules.h"
int main(void){
 HsgMode mode={0};
 for(unsigned direction=0;direction<2;direction++){
  unsigned prev=rt_grape_weight(&mode);
  assert(prev==(direction?1000:0));
  assert(hsg_begin(&mode,0));
  assert(rt_grape_weight(&mode)==prev);
  for(unsigned i=0;i<16;i++){
   hsg_advance(&mode,HSG_SWITCH/16.f);
   unsigned now=rt_grape_weight(&mode);
   assert(direction?now<prev:now>prev);
   if(i==7)assert(now==500);
   prev=now;
  }
  hsg_advance(&mode,.001f);
  assert(mode.grape==1-direction && rt_grape_weight(&mode)==prev);
 }
 assert(rt_availability(0,3,0,0,1,0,0)==RT_DIM);
 assert(rt_availability(0,3,2,0,0,0,0)==RT_DIM);
 assert(rt_availability(3,3,0,0,0,0,0)==0);
 assert(rt_availability(0,3,0,0,0,0,0)==RT_OUT);
 assert(rt_availability(0,3,0,0,0,1,0)==0);
 assert(rt_availability(0,100,0,0,0,0,1)==0);
 assert(rt_availability(0,0,0,0,0,0,0)==0);
 assert(rt_availability(0,0,0,1,0,0,0)==RT_OUT);
 return 0;
}
