#include "../ml_api.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static int nearf(float a,float b){return fabsf(a-b)<.14f;}
int main(void){
 const MlRuntimeApi*a=mechlab_get_api(ML_RUNTIME_ABI);assert(a);
 MlFrameSpec f={sizeof f,100,100,0,12.5f,1.5f,12.5f,1.25f,0,2,.5f,ML_FEATURE_SPRINT|ML_FEATURE_JETS};
 assert(a->bind(321,765,&f));
 assert(a->bind(322,766,&f));
 MlModifier matrix={0};matrix.size=sizeof matrix;matrix.cooling_mul=1.5f;
 assert(a->set_modifier(321,765,0x53434F4F4C4D4154ULL,&matrix));
 assert(a->set_modifier(321,765,0x53434F4F4C4D4154ULL,&matrix));
 MlSnapshot s={.size=sizeof s};assert(a->get_snapshot(321,765,&s));
 assert(nearf(s.cooling_per_sec,18.75f));
 assert(a->get_snapshot(322,766,&s)&&nearf(s.cooling_per_sec,12.5f));
 assert(a->set_inputs(321,765,ML_INPUT_SPRINT|ML_FWD));
 for(int i=0;i<30;i++){assert(a->generate_heat(321,765,100.f/6.f*.1f));ml_runtime_tick(.1f);}
 assert(a->get_snapshot(321,765,&s)&&nearf(s.heat,50.f));
 assert(a->set_inputs(321,765,0));
 for(int i=0;i<15;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(321,765,&s));float h=s.heat;
 for(int i=0;i<10;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(321,765,&s));
 assert(nearf(h-s.heat,18.75f*.1f*10));
 /* Thrust charges exactly once while airborne; fuel regen stays paused in glide. */
 assert(a->set_inputs(321,765,ML_INPUT_JETS_ACTIVE));
 assert(a->spend_fuel(321,765,8.f));
 assert(a->spend_fuel(321,765,4.f));
 assert(a->get_snapshot(321,765,&s)&&nearf(s.fuel,88.f));
 for(int i=0;i<50;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(321,765,&s)&&nearf(s.fuel,88.f));
 assert(a->set_inputs(321,765,0));
 for(int i=0;i<20;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(321,765,&s)&&s.fuel>88.f);
 /* Heat must dissipate in flight even if Shift remains held. */
 assert(a->adjust(321,765,50,0));
 assert(a->set_inputs(321,765,ML_FWD|ML_INPUT_SPRINT|ML_INPUT_JETS_ACTIVE));
 assert(a->get_snapshot(321,765,&s)&&!(s.flags&ML_FLAG_SPRINTING));
 for(int i=0;i<20;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(321,765,&s)&&s.heat<50.f);
 a->local_pilot(321,765);ml_runtime_hud(&s);assert(s.entity==321);
 ml_runtime_reset();ml_runtime_hud(&s);assert(s.entity==0);
 puts("Scout shared resource integration tests passed.");
 return 0;
}
