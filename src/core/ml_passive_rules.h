#ifndef ML_PASSIVE_RULES_H
#define ML_PASSIVE_RULES_H
#include <stdint.h>
/* Mech Lab core passive rules v1. Values are deliberately centralized so
 * frame/weapon adapters and the stat inspector use identical coefficients.
 * A new passive defaults to neutral. Each frame may support a subset. */
typedef struct MlPassiveRule {
 float cooling_mul, ammo_mul, rate_mul, spread_mul;
 float walk_mul, sprint_mul, heat_mul, health_mul;
 float fuel_regen_mul, heat_capacity_add, fuel_capacity_add;
 int armor_add, omni_sprint;
 float turn_mul, velocity_mul, ballistic_velocity_mul, all_rate_mul, weapon_damage_mul;
 float energy_damage_mul, charge_mul, reload_mul, cockpit_mul, arm_mul, spall_mul, blast_mul;
 float heat_capacity_mul, stomp_mul, stomp_stagger_mul, utility_ammo_mul, utility_cooldown_mul;
 float auxiliary_mul, resupply_mul;
 int arm_armor_add, micro_foundry, pilot_heal;
 int distributed_armor_add, sprint_fuel, environmental_insulation;
 float zone_health_mul;
} MlPassiveRule;
static uint32_t ml_utility_reserve(uint32_t base,float multiplier){
 const float scaled=base*multiplier+.5f;
 if(!(scaled>=1.f))return base;
 return scaled>=2047.f?2047u:(uint32_t)scaled;
}
/* Match native passive rounding and the magazine's network limit. */
static uint32_t ml_deployed_magazine_capacity(double base,float multiplier){
 const double scaled=base*(double)multiplier+.5;
 if(!(base>=1.0 && base<=1000000.0 && scaled>=1.0))return 0;
 return scaled>=2047.0?2047u:(uint32_t)scaled;
}
static int ml_rule_eq(const char*a,const char*b){
 if(!a||!b)return 0;while(*a&&*b){if(*a++!=*b++)return 0;}return !*a&&!*b;
}
static MlPassiveRule ml_passive_rule(const char *id){
 MlPassiveRule r={1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,0.f,0.f,0,0,
  1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f,1.f};
 r.zone_health_mul=1.f;
 if(ml_rule_eq(id,"somethinglurks.passive.internal-cooling-matrix"))r.cooling_mul=1.5f;
 else if(ml_rule_eq(id,"somethinglurks.passive.internal-magazine"))r.ammo_mul=1.25f;
 else if(ml_rule_eq(id,"somethinglurks.passive.bulk-internal-magazine")){
  r.ammo_mul=1.5f;r.walk_mul=.90f;r.sprint_mul=.90f;
 }
 else if(ml_rule_eq(id,"somethinglurks.passive.advanced-ballistic-feed"))r.rate_mul=1.2f;
 else if(ml_rule_eq(id,"somethinglurks.passive.overclocked-servos")){
  r.sprint_mul=1.35f;r.heat_mul=1.30f;
 }
 else if(ml_rule_eq(id,"somethinglurks.passive.enhanced-actuators"))r.omni_sprint=1;
 else if(ml_rule_eq(id,"somethinglurks.passive.fuel-system"))r.sprint_fuel=1;
 else if(ml_rule_eq(id,"somethinglurks.passive.environmental-insulation"))r.environmental_insulation=1;
 else if(ml_rule_eq(id,"somethinglurks.passive.expanded-fuel-tanks"))r.fuel_capacity_add=50.f;
 else if(ml_rule_eq(id,"somethinglurks.passive.atmospheric-fuel-condenser"))r.fuel_regen_mul=1.5f;
 else if(ml_rule_eq(id,"somethinglurks.passive.applique-armor")){
  r.health_mul=1.15f;r.armor_add=1;r.walk_mul=r.sprint_mul=.80f;
 }
 else if(ml_rule_eq(id,"somethinglurks.passive.triple-heat-sink"))r.heat_capacity_add=50.f;
 else if(ml_rule_eq(id,"somethinglurks.passive.gyroscopic-stabilisers"))r.spread_mul=.70f;
 else if(ml_rule_eq(id,"somethinglurks.passive.lightweight-transmission")){r.walk_mul=r.sprint_mul=1.15f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.enhanced-servo-motors")){r.turn_mul=1.30f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.precision-fire-control")){r.spread_mul=.75f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.high-pressure-chambers")){r.ballistic_velocity_mul=1.15f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.capacitor-overcharge")){r.energy_damage_mul=1.15f;r.heat_mul=1.20f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.optimized-charge-circuitry")){r.charge_mul=.75f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.automated-loading-mechanism")){r.reload_mul=.70f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.reinforced-stomp-actuators")){r.stomp_mul=3.f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.enhanced-hydraulic-pressure")){r.stomp_stagger_mul=1.50f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.reinforced-internal-structure")){r.health_mul=1.25f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.hardened-cockpit")){r.cockpit_mul=1.50f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.armored-weapon-housings")){r.arm_mul=1.50f;r.arm_armor_add=1;}
 else if(ml_rule_eq(id,"somethinglurks.passive.heavy-composite-plating")){r.armor_add=r.distributed_armor_add=1;r.walk_mul=r.sprint_mul=.85f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.internal-spall-liner")){r.spall_mul=.75f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.blast-dampeners")){r.blast_mul=.70f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.expanded-utility-reservoir")){r.utility_ammo_mul=1.50f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.rapid-utility-cycling")){r.utility_cooldown_mul=.75f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.improved-coolant-circulation")){r.cooling_mul=1.25f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.thermal-buffer")){r.heat_capacity_mul=1.30f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.efficient-power-distribution")){r.heat_mul=.80f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.auxiliary-power-bus")){r.auxiliary_mul=1.25f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.optimized-resupply-ports")){r.resupply_mul=1.50f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.dreadnought-protocol")){r.health_mul=r.arm_mul=r.zone_health_mul=1.40f;r.armor_add=r.distributed_armor_add=1;r.walk_mul=r.sprint_mul=.75f;r.turn_mul=.80f;r.pilot_heal=1;}
 else if(ml_rule_eq(id,"somethinglurks.passive.marksman-protocol")){r.spread_mul=.35f;r.velocity_mul=1.20f;r.all_rate_mul=.85f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.berserker-protocol")){r.all_rate_mul=1.40f;r.weapon_damage_mul=1.20f;r.ammo_mul=.70f;r.heat_mul=1.30f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.vanguard-protocol")){r.walk_mul=r.sprint_mul=1.20f;r.turn_mul=1.10f;r.stomp_mul=4.f;r.spread_mul=1.25f;}
 else if(ml_rule_eq(id,"somethinglurks.passive.quartermaster-protocol")){r.ammo_mul=2.f;r.utility_ammo_mul=1.50f;r.walk_mul=r.sprint_mul=.65f;}
 return r;
}
/* One loadout may have multiple passive slots. Combine their effects once,
 * using multiply for rates and addition for reserves/armor. This same
 * reducer is used by the stat inspector and native record editor. */
static MlPassiveRule ml_passive_merge(MlPassiveRule a,MlPassiveRule b){
 a.cooling_mul*=b.cooling_mul;a.ammo_mul*=b.ammo_mul;
 a.rate_mul*=b.rate_mul;a.spread_mul*=b.spread_mul;
 a.walk_mul*=b.walk_mul;a.sprint_mul*=b.sprint_mul;
 a.heat_mul*=b.heat_mul;a.health_mul*=b.health_mul;
 a.fuel_regen_mul*=b.fuel_regen_mul;
 a.heat_capacity_add+=b.heat_capacity_add;
 a.fuel_capacity_add+=b.fuel_capacity_add;
 a.armor_add+=b.armor_add;a.omni_sprint|=b.omni_sprint;
 a.sprint_fuel|=b.sprint_fuel;
 a.environmental_insulation|=b.environmental_insulation;
 a.turn_mul*=b.turn_mul;
 a.velocity_mul*=b.velocity_mul;
 a.ballistic_velocity_mul*=b.ballistic_velocity_mul;
 a.all_rate_mul*=b.all_rate_mul;
 a.weapon_damage_mul*=b.weapon_damage_mul;
 a.energy_damage_mul*=b.energy_damage_mul;
 a.charge_mul*=b.charge_mul;
 a.reload_mul*=b.reload_mul;
 a.cockpit_mul*=b.cockpit_mul;
 a.arm_mul*=b.arm_mul;
 a.spall_mul*=b.spall_mul;
 a.blast_mul*=b.blast_mul;
 a.heat_capacity_mul*=b.heat_capacity_mul;
 a.stomp_mul*=b.stomp_mul;
 a.stomp_stagger_mul*=b.stomp_stagger_mul;
 a.utility_ammo_mul*=b.utility_ammo_mul;
 a.utility_cooldown_mul*=b.utility_cooldown_mul;
 a.auxiliary_mul*=b.auxiliary_mul;
 a.resupply_mul*=b.resupply_mul;
 a.arm_armor_add+=b.arm_armor_add;
 a.distributed_armor_add+=b.distributed_armor_add;
 a.zone_health_mul*=b.zone_health_mul;
 a.micro_foundry|=b.micro_foundry;
 a.pilot_heal|=b.pilot_heal;
 return a;
}
#define ML_ARMOR_CAP 6u
#define ML_HEALTH_ZONE_COUNT 38
#define ML_HEALTH_ZONE_STRIDE 0x228
typedef struct MlArmorBalance {
 uint32_t armor;
 float integrity;
} MlArmorBalance;

static MlArmorBalance ml_armor_balance(uint32_t armor,int bonus,float integrity){
 uint32_t rated=armor+(uint32_t)bonus;
 uint32_t excess=rated>ML_ARMOR_CAP?rated-ML_ARMOR_CAP:0u;
 return (MlArmorBalance){rated-excess,integrity*(1.f+.05f*excess)};
}

/* Internal per-spawn binding. Public runtime and energy ABIs stay stable. */
void ml_runtime_set_passives(uint32_t entity,uint32_t unit,MlPassiveRule rules);
MlPassiveRule ml_runtime_passives(uint32_t entity,uint32_t unit);
#endif
