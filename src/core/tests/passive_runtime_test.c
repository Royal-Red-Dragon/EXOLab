#include "../ml_api.h"
#include "../ml_passive_rules.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
void ml_runtime_set_passives(uint32_t entity,uint32_t unit,MlPassiveRule rules);
static int approx(float a,float b){return fabsf(a-b)<.15f;}
int main(void){
 const MlRuntimeApi*a=mechlab_get_api(ML_RUNTIME_ABI);assert(a);
 MlFrameSpec f={sizeof f,100,100,0,12.5f,1.5f,12.5f,1.25f,0,2,.5f,ML_FEATURE_SPRINT|ML_FEATURE_JETS};
 assert(a->bind(240,241,&f));
 MlPassiveRule r=ml_passive_rule("somethinglurks.passive.expanded-fuel-tanks");
 MlModifier m={0};m.size=sizeof m;m.fuel_capacity_add=r.fuel_capacity_add;
 assert(a->set_modifier(240,241,1,&m));
 MlSnapshot s={.size=sizeof s};assert(a->get_snapshot(240,241,&s));
 assert(approx(s.max_fuel,150.f)&&approx(s.fuel,150.f));
 assert(a->set_modifier(240,241,1,0));
 assert(a->get_snapshot(240,241,&s)&&approx(s.max_fuel,100.f)&&s.fuel<=100.f);
 r=ml_passive_rule("somethinglurks.passive.overclocked-servos");
 m=(MlModifier){0};m.size=sizeof m;m.sprint_speed_mul=r.sprint_mul;m.heat_generation_mul=r.heat_mul;
 assert(a->set_modifier(240,241,2,&m));
 assert(a->get_snapshot(240,241,&s)&&approx(s.sprint_speed_mul,2.7f)&&approx(s.heat_generation_mul,1.3f));
 r=ml_passive_rule("somethinglurks.passive.bulk-internal-magazine");
 m=(MlModifier){0};m.size=sizeof m;m.walk_speed_mul=r.walk_mul;m.sprint_speed_mul=r.sprint_mul;
 assert(a->set_modifier(240,241,2,&m));
 assert(a->get_snapshot(240,241,&s)&&approx(s.walk_speed_mul,.9f)&&approx(s.sprint_speed_mul,1.8f));
 r=ml_passive_rule("somethinglurks.passive.triple-heat-sink");
 m=(MlModifier){0};m.size=sizeof m;m.heat_capacity_add=r.heat_capacity_add;
 assert(a->set_modifier(240,241,2,&m));
 assert(a->get_snapshot(240,241,&s)&&approx(s.max_heat,150.f));
 r=ml_passive_rule("somethinglurks.passive.enhanced-actuators");
 m=(MlModifier){0};m.size=sizeof m;m.flags=r.omni_sprint?ML_MOD_OMNI_SPRINT:0;
 assert(a->set_modifier(240,241,2,&m));
 const uint32_t directions[]={ML_FWD,ML_BACK,ML_LEFT,ML_RIGHT,ML_BACK|ML_RIGHT};
 for(unsigned i=0;i<sizeof directions/sizeof directions[0];i++){
  assert(a->set_inputs(240,241,directions[i]|ML_INPUT_SPRINT));
  assert(a->get_snapshot(240,241,&s)&&(s.flags&ML_FLAG_SPRINTING));
  assert(a->set_inputs(240,241,directions[i]));
  assert(a->get_snapshot(240,241,&s)&&!(s.flags&ML_FLAG_SPRINTING));
 }
 assert(a->set_inputs(240,241,ML_LEFT|ML_INPUT_SPRINT));
 assert(a->set_modifier(240,241,2,0));
 assert(a->get_snapshot(240,241,&s)&&!(s.flags&ML_FLAG_SPRINTING));
 r=ml_passive_rule("somethinglurks.passive.fuel-system");
 assert(ml_passive_merge(ml_passive_rule(NULL),r).sprint_fuel);
 ml_runtime_set_passives(240,241,r);
 assert(a->adjust(240,241,100.f,0.f));
 assert(a->set_inputs(240,241,ML_FWD|ML_INPUT_SPRINT));
 assert(a->get_snapshot(240,241,&s)&&(s.flags&ML_FLAG_SPRINT_FUEL)&&(s.flags&ML_FLAG_SPRINTING));
 assert(a->spend_fuel(240,241,100.f));
 assert(a->get_snapshot(240,241,&s)&&!(s.flags&ML_FLAG_SPRINTING)&&s.fuel==0.f);
 ml_runtime_reset();puts("Runtime: expanded fuel full on spawn, heat cap, servo speed, omni sprint, tradeoff and rollback passed.");return 0;
}
