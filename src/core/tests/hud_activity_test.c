#include "../ml_hud_activity.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 MlHudActivity s={0};
 assert(ml_hud_activity_step(&s,.1f,74,0,1000,0));
 for(int i=0;i<17;i++)ml_hud_activity_step(&s,.1f,74,0,1000,0);
 assert(!ml_hud_activity_step(&s,.1f,74,0,1000,0));
 assert(ml_hud_activity_step(&s,.1f,74,10,1000,0)); /* heat change wakes */
 for(int i=0;i<18;i++)ml_hud_activity_step(&s,.1f,74,10,1000,0);
 assert(!ml_hud_activity_step(&s,.1f,74,10,1000,0));
 assert(ml_hud_activity_step(&s,.1f,74,10,999,0)); /* fuel change wakes */
 for(int i=0;i<18;i++)ml_hud_activity_step(&s,.1f,74,10,999,ML_FLAG_OVERHEAT);
 assert(ml_hud_activity_step(&s,.1f,74,10,999,ML_FLAG_OVERHEAT)); /* critical never hidden */
 for(int i=0;i<18;i++)ml_hud_activity_step(&s,.1f,74,10,999,0);
 assert(!ml_hud_activity_step(&s,.1f,74,10,999,0));
 assert(!ml_hud_activity_step(&s,.1f,0,0,0,0));
 assert(ml_hud_activity_step(&s,.1f,75,0,1000,0));
 puts("HUD inactivity/wake/critical-state tests passed.");
 return 0;
}
