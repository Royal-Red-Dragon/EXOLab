#include "../ml_passive_rules.h"
#include "../ml_api.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
static int closef(float a,float b){return fabsf(a-b)<0.001f;}
int main(void){
 MlPassiveRule stock=ml_passive_rule("");
 assert(closef(stock.cooling_mul,1) && closef(stock.ammo_mul,1));
 assert(closef(ml_passive_rule("somethinglurks.passive.internal-cooling-matrix").cooling_mul,1.5f));
 assert(closef(ml_passive_rule("somethinglurks.passive.internal-magazine").ammo_mul,1.25f));
 MlPassiveRule bulk=ml_passive_rule("somethinglurks.passive.bulk-internal-magazine");
 assert(closef(bulk.ammo_mul,1.5f)&&closef(bulk.walk_mul,.9f)&&closef(bulk.sprint_mul,.9f));
 assert(closef(ml_passive_rule("somethinglurks.passive.advanced-ballistic-feed").rate_mul,1.2f));
 MlPassiveRule oc=ml_passive_rule("somethinglurks.passive.overclocked-servos");
 assert(closef(oc.sprint_mul,1.35f)&&closef(oc.heat_mul,1.3f));
 assert(ml_passive_rule("somethinglurks.passive.enhanced-actuators").omni_sprint);
 assert(closef(ml_passive_rule("somethinglurks.passive.expanded-fuel-tanks").fuel_capacity_add,50.f));
 assert(closef(ml_passive_rule("somethinglurks.passive.atmospheric-fuel-condenser").fuel_regen_mul,1.5f));
 MlPassiveRule armor=ml_passive_rule("somethinglurks.passive.applique-armor");
 assert(armor.armor_add==1 && closef(armor.health_mul,1.15f));
 assert(closef(armor.walk_mul,.8f) && closef(armor.sprint_mul,.8f));
 assert(closef(ml_passive_rule("somethinglurks.passive.triple-heat-sink").heat_capacity_add,50.f));
 assert(closef(ml_passive_rule("somethinglurks.passive.gyroscopic-stabilisers").spread_mul,.7f));
 MlPassiveRule dread=ml_passive_rule("somethinglurks.passive.dreadnought-protocol");
 assert(dread.pilot_heal && dread.armor_add==1 && closef(dread.turn_mul,.8f));
 MlPassiveRule marksman=ml_passive_rule("somethinglurks.passive.marksman-protocol");
 MlPassiveRule pressure=ml_passive_rule("somethinglurks.passive.high-pressure-chambers");
 MlPassiveRule precision=ml_passive_merge(marksman,pressure);
 assert(closef(precision.spread_mul,.35f) && closef(precision.all_rate_mul,.85f));
 assert(closef(precision.velocity_mul*precision.ballistic_velocity_mul,1.38f));
 MlPassiveRule vanguard=ml_passive_rule("somethinglurks.passive.vanguard-protocol");
 MlPassiveRule stomp=ml_passive_rule("somethinglurks.passive.reinforced-stomp-actuators");
 assert(closef(ml_passive_merge(vanguard,stomp).stomp_mul,12.f));
 MlPassiveRule heavy=ml_passive_rule("somethinglurks.passive.heavy-composite-plating");
 MlPassiveRule armor_stack=ml_passive_merge(dread,heavy);
 assert(armor_stack.armor_add==2 && armor_stack.distributed_armor_add==2);
 assert(closef(armor_stack.arm_mul,1.4f)&&closef(armor_stack.zone_health_mul,1.4f));
 MlArmorBalance under=ml_armor_balance(3,2,1.4f);
 MlArmorBalance at=ml_armor_balance(4,2,1.4f);
 MlArmorBalance over=ml_armor_balance(6,2,1.4f);
 MlArmorBalance high_base=ml_armor_balance(7,0,1.f);
 assert(under.armor==5 && closef(under.integrity,1.4f));
 assert(at.armor==6 && closef(at.integrity,1.4f));
 assert(over.armor==6 && closef(over.integrity,1.54f));
 assert(high_base.armor==6 && closef(high_base.integrity,1.05f));
 MlPassiveRule quartermaster=ml_passive_rule("somethinglurks.passive.quartermaster-protocol");
 assert(closef(quartermaster.ammo_mul,2.f) && closef(quartermaster.utility_ammo_mul,1.5f));
 assert(ml_utility_reserve(100,quartermaster.utility_ammo_mul)==150);
 assert(ml_utility_reserve(50,quartermaster.utility_ammo_mul)==75);
 assert(ml_utility_reserve(20,quartermaster.utility_ammo_mul)==30);
 assert(ml_utility_reserve(750,quartermaster.utility_ammo_mul)==1125);
 puts("Legacy modifiers and protocol tradeoffs passed.");return 0;
}
