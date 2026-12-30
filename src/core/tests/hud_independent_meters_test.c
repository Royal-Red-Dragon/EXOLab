#include "../ml_hud_activity.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 MlHudMeters s={0};
 assert(ml_hud_meters_step(&s,.1f,23,0,1000,0)==ML_HUD_HEAT);
 for(int i=0;i<18;i++)ml_hud_meters_step(&s,.1f,23,0,1000,0);
 assert(ml_hud_meters_step(&s,.1f,23,0,1000,0)==0);
 assert(ml_hud_meters_step(&s,.1f,23,100,1000,ML_FLAG_SPRINTING)==ML_HUD_HEAT);
 assert(ml_hud_meters_step(&s,.1f,23,100,990,ML_FLAG_SPRINTING)==(ML_HUD_HEAT|ML_HUD_FUEL));
 for(int i=0;i<18;i++)ml_hud_meters_step(&s,.1f,23,100,990,ML_FLAG_SPRINTING);
 assert(ml_hud_meters_step(&s,.1f,23,100,990,ML_FLAG_SPRINTING)==ML_HUD_HEAT);
 assert(ml_hud_meters_step(&s,.1f,23,100,990,ML_FLAG_OVERHEAT)==ML_HUD_HEAT);
 assert(ml_hud_meters_step(&s,.1f,23,100,990,ML_FLAG_JETS_BURNING)==(ML_HUD_HEAT|ML_HUD_FUEL));
 assert(ml_hud_meters_step(&s,.1f,0,0,0,0)==0);
 puts("Independent Heat/Fuel activity passes");return 0;
}
