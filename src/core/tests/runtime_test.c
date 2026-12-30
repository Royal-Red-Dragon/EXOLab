#include "../ml_api.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
void ml_runtime_clear_pilot(uint32_t entity,uint32_t unit);
static int approx(float a,float b){return fabsf(a-b)<0.12f;}
int main(void){
 const MlRuntimeApi *a=mechlab_get_api(ML_RUNTIME_ABI);
 assert(a&&a->abi==ML_RUNTIME_ABI&&mechlab_get_api(1)==NULL);
 MlFrameSpec f={sizeof f,100,100,100.f/6,100.f/8,1.5f,100.f/8,1.25f,40,2,0.5f,ML_FEATURE_SPRINT|ML_FEATURE_JETS};
 assert(a->bind(11,22,&f)&&a->bind(12,23,&f));
 assert(a->set_inputs(11,22,ML_FWD|ML_INPUT_SPRINT));
 MlSnapshot check={.size=sizeof check};
 assert(a->get_snapshot(11,22,&check)&&(check.flags&ML_FLAG_SPRINTING));
 for(int i=0;i<60;i++)ml_runtime_tick(.1f);
 MlSnapshot s={.size=sizeof s};assert(a->get_snapshot(11,22,&s));
 assert(approx(s.heat,100.f)&&(s.flags&ML_FLAG_OVERHEAT));
 assert(a->get_snapshot(12,23,&s)&&approx(s.heat,0.f));
 assert(a->set_inputs(11,22,0));for(int i=0;i<60;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(11,22,&s)&&s.heat<50.f);
 MlModifier cool={0};cool.size=sizeof cool;cool.cooling_mul=2.f;
 assert(a->set_modifier(11,22,0xCAFE,&cool));
 assert(a->get_snapshot(11,22,&s)&&approx(s.cooling_per_sec,25.f));
 assert(a->set_modifier(11,22,0xCAFE,&cool));
 assert(a->get_snapshot(11,22,&s)&&approx(s.cooling_per_sec,25.f));
 MlModifier omni={0};omni.size=sizeof omni;omni.flags=ML_MOD_OMNI_SPRINT;
 assert(a->set_modifier(11,22,0xFADE,&omni));
 assert(a->set_inputs(11,22,ML_BACK|ML_INPUT_SPRINT));
 assert(a->get_snapshot(11,22,&s)&&(s.flags&ML_FLAG_SPRINTING));
 for(int i=0;i<20;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(11,22,&s)&&s.heat>0.f&&(s.flags&ML_FLAG_OMNI_SPRINT));
 assert(a->adjust(11,22,20,-30));assert(a->get_snapshot(11,22,&s)&&s.fuel<100.f);
 assert(!a->adjust(11,22,0,-99999));
 MlVentResult v={.size=sizeof v};float h=s.heat, fuel=s.fuel;
 assert(a->vent(11,22,.5f,.25f,&v)&&approx(v.removed_heat,h*.5f)&&approx(v.removed_fuel,fuel*.25f));
 MlModifier hot={0};hot.size=sizeof hot;hot.heat_generation_mul=.5f;hot.fuel_use_mul=2.f;
 assert(a->set_modifier(11,22,0xD00D,&hot));
 assert(a->get_snapshot(11,22,&s)&&approx(s.heat_generation_mul,.5f));
 float oldheat=s.heat;assert(a->generate_heat(11,22,10.f));
 assert(a->get_snapshot(11,22,&s)&&approx(s.heat,oldheat+5.f));
 float oldfuel=s.fuel;assert(a->spend_fuel(11,22,5.f));
 assert(a->get_snapshot(11,22,&s)&&approx(s.fuel,oldfuel-10.f));
 assert(a->set_modifier(11,22,0xCAFE,NULL));
 assert(a->get_snapshot(11,22,&s)&&approx(s.cooling_per_sec,12.5f));
 a->local_pilot(11,22);ml_runtime_hud(&s);assert(s.entity==11);
 ml_runtime_plasma_fuel_lock(11,22,1);
 ml_runtime_clear_pilot(11,22);
 for(int i=0;i<30;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(11,22,&s)&&s.fuel==0.f);
 ml_runtime_plasma_fuel_lock(11,22,0);
 for(int i=0;i<30;i++)ml_runtime_tick(.1f);
 assert(a->get_snapshot(11,22,&s)&&s.fuel>0.f);
 a->unbind(11,22);ml_runtime_hud(&s);assert(s.entity==0);
 ml_runtime_reset();assert(!a->get_snapshot(12,23,&s));
 puts("Runtime tests passed.");return 0;
}
