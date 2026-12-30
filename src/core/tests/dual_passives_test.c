#include "../ml_passive_rules.h"
#include <assert.h>
#include <stdio.h>
static int close_enough(float a,float b){return a-b<.001f && a-b>-.001f;}
int main(void){
 MlPassiveRule r=ml_passive_merge(
  ml_passive_rule("somethinglurks.passive.internal-cooling-matrix"),
  ml_passive_rule("somethinglurks.passive.expanded-fuel-tanks"));
 assert(close_enough(r.cooling_mul,1.5f)&&close_enough(r.fuel_capacity_add,50.f));
 r=ml_passive_merge(ml_passive_rule("somethinglurks.passive.bulk-internal-magazine"),
  ml_passive_rule("somethinglurks.passive.overclocked-servos"));
 assert(close_enough(r.ammo_mul,1.5f)&&close_enough(r.walk_mul,.9f));
 assert(close_enough(r.sprint_mul,.9f*1.35f)&&close_enough(r.heat_mul,1.3f));
 r=ml_passive_merge(ml_passive_rule("somethinglurks.passive.quartermaster-protocol"),
  ml_passive_rule("somethinglurks.passive.bulk-internal-magazine"));
 assert(ml_deployed_magazine_capacity(500,r.ammo_mul)==1500);
 assert(ml_deployed_magazine_capacity(1350,r.ammo_mul)==2047);
 assert(ml_deployed_magazine_capacity(500,1.f)==500);
 assert(!ml_deployed_magazine_capacity(0,r.ammo_mul));
 puts("Dual-passive aggregation and tradeoff test passed.");return 0;
}
