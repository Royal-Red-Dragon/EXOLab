#include "ml_precision_targets.h"
#include <assert.h>
int main(void){
 uintptr_t config=0x1234567800ull;
 for(unsigned i=0;i<38;i++){
  PrecisionTrace t={0};
  uintptr_t address=config+0x208+i*0x228;
  precision_observe(&t,config,address);
  precision_observe(&t,config,address);
  unsigned zone=precision_index(t,config);
  assert(zone==i);
  unsigned tier=precision_tier(PRECISION_GUNSHIP,zone);
  assert(tier==(i>=1 && i<=4?3:1));
  assert(precision_scale(719,tier)==(tier==3?2157:719));
  assert(precision_tier(PRECISION_CANNON,zone)==(i==1?3:1));
  assert(precision_tier(99,zone)==1);
  assert(precision_index(t,config+8)==UINT32_MAX);
  precision_observe(&t,config,address+0x228);
  assert(precision_index(t,config)==UINT32_MAX);
 }
 uintptr_t bad[]={0,config+0x40,config+0x209,config+0x208+38*0x228};
 for(int i=0;i<4;i++){
  PrecisionTrace t={0};
  precision_observe(&t,config,bad[i]);
  assert(precision_tier(PRECISION_GUNSHIP,precision_index(t,config))==1);
 }
 return 0;
}
