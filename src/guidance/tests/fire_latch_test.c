#include <assert.h>
#include "../ballista_fire_latch.h"
int main(void){
 SlFireLatch left={0},right={0};
 assert(!sl_fire_latch_poll(&left,1,0));
 assert(!sl_fire_latch_poll(&left,1,1));
 assert(!sl_fire_latch_poll(&right,0,1));
 assert(sl_fire_latch_poll(&left,0,1));
 assert(!sl_fire_latch_poll(&left,0,1));
 assert(!sl_fire_latch_poll(&right,1,1));
 assert(!sl_fire_latch_poll(&right,0,0));
 assert(!sl_fire_latch_poll(&right,1,1));
 sl_fire_latch_reset(&right);
 assert(!sl_fire_latch_poll(&right,0,1));
 assert(!sl_fire_latch_poll(&left,1,0));
 assert(!sl_fire_latch_poll(&right,1,0));
 assert(!sl_fire_latch_poll(&left,1,1));
 assert(!sl_fire_latch_poll(&right,1,1));
 assert(sl_fire_latch_poll(&left,0,1));
 assert(right.down && sl_fire_latch_poll(&right,0,1));
 assert(!sl_fire_latch_poll(&left,0,1));
 assert(!sl_fire_latch_poll(&right,0,1));
 return 0;
}
