#include "../ml_api.h"
#include <assert.h>
#include <stdio.h>
static int near(float x,float y){return x-y<.01f&&x-y>-.01f;}
int main(void){
 const MlRuntimeApi*a=mechlab_get_api(ML_RUNTIME_ABI);assert(a);
 MlFrameSpec soldier={sizeof soldier,150.f,80.f,0.f,9.75f,2.5f,15.25f,1.0f,0.f,2.f,.45f,ML_FEATURE_SPRINT};
 assert(a->bind(200,300,&soldier));
 MlModifier cooling={0};cooling.size=sizeof cooling;cooling.cooling_mul=1.5f;
 MlModifier fuel={0};fuel.size=sizeof fuel;fuel.fuel_capacity_add=50.f;
 assert(a->set_modifier(200,300,0x51,&cooling));
 assert(a->set_modifier(200,300,0x52,&fuel));
 MlSnapshot s={.size=sizeof s};assert(a->get_snapshot(200,300,&s));
 assert(near(s.max_heat,150.f)&&near(s.cooling_per_sec,14.625f));
 assert(near(s.max_fuel,130.f)&&near(s.fuel,130.f));
 assert(!(s.features&ML_FEATURE_JETS) && (s.features&ML_FEATURE_SPRINT));
 assert(a->set_inputs(200,300,ML_FWD|ML_INPUT_SPRINT));
 assert(a->get_snapshot(200,300,&s) && (s.flags&ML_FLAG_SPRINTING));
 assert(a->set_modifier(200,300,0x52,0));
 assert(a->get_snapshot(200,300,&s)&&near(s.max_fuel,80.f));
 ml_runtime_reset();puts("Soldier dual modifiers + custom reactor numeric baseline + no-jets runtime passed.");return 0;
}
