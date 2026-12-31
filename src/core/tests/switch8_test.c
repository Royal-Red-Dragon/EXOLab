#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define HF_MOD_EXPORT
typedef void HfMod;
#define HF_API(x) ((struct Logger*)0)
struct Logger{void (*log)(void*,const char*,...);};
#include "../../scout/stride_switch.h"
#include "../../frames/sprint_ramp.h"
int main(){
 for(int slot=0;slot<4;slot++){
  uint32_t unit=6076+slot;
  int count=0;
  for(int i=0;i<=100;i++){
   exolab_sc8_request(slot,unit,exolab_stride(.01f*i));
   if(exolab_sc8_get(slot) && !exolab_sc8_running(unit)){
    assert(i>50&&i<60);exolab_sc8_ack(slot,unit,2);count++;
   }
  }
  assert(count==1&&exolab_sc8_running(unit));
  exolab_sc8_request(slot,unit,.50f);assert(exolab_sc8_get(slot)==unit);
  exolab_sc8_request(slot,unit,.4f);assert(!exolab_sc8_get(slot));
  exolab_sc8_ack(slot,unit,1);assert(!exolab_sc8_running(unit));
  exolab_sc8_ack(slot,unit,2);assert(!exolab_sc8_running(unit));
 }
 puts("PASS local and three peers: switching thresholds, release and stale acknowledgement");
}
