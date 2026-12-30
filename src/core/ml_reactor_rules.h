#ifndef ML_REACTOR_RULES_H
#define ML_REACTOR_RULES_H
#include "ml_api.h"
#define ML_PROMETHEUS_RECOVERY .98f

typedef struct MlReactorRule {
 float movement, turn, heat, cooling, capacity;
 float core_health, module_health, arm_health;
 float utility_cooldown, fire_rate, energy_damage, energy_charge;
 float meltdown_seconds;
 float fuel_capacity, fuel_recharge;
} MlReactorRule;

static MlReactorRule ml_reactor_rule(const char *id){
 static const struct {const char *id;MlReactorRule rule;} options[]={
  {"somethinglurks.reactor.speed-of-liberty",{1.25f,1.15f,1.30f,.80f,1, 1,1,1, 1,1,1,1,0}},
  {"somethinglurks.reactor.thermal-cycler",{.90f,1,1,1.60f,1.25f, 1,1,1, 1,1,1,1,0}},
  {"somethinglurks.reactor.ironheart",{.80f,.90f,.75f,1,1.50f, 1.15f,1,1, 1,1,1,1,0}},
  {"somethinglurks.reactor.prometheus",{1,1.15f,1.60f,1,1, .85f,1,1, 1,1,1.25f,.75f,10}},
  {"somethinglurks.reactor.endurance",{.90f,.90f,.75f,1,1.10f, 1,1,1, .70f,1,1,1,0}},
  {"somethinglurks.reactor.thunderbolt",{1,1,1,.75f,.70f, 1,1,1, .80f,1.10f,1,.60f,0}},
  {"somethinglurks.reactor.unyielding",{.85f,.85f,1,1,1.25f, 1.15f,1.15f,1.15f, 1,1,1,1,0}},
  {"somethinglurks.reactor.fuel-cycler",{1,1,1,.75f,.75f, 1,1,1, 1,1,1,1,0, 1.50f,1.50f}}
 };
 for(unsigned i=0;id&&i<sizeof options/sizeof options[0];i++){
  const char *a=id,*b=options[i].id;
  while(*a && *a==*b){a++;b++;}
  if(*a==*b)return options[i].rule;
 }
 return (MlReactorRule){1,1,1,1,1, 1,1,1, 1,1,1,1,0};
}
static MlReactorValues ml_reactor_resources(MlReactorValues base,MlReactorRule rule){
 if(rule.meltdown_seconds>0.f)base.restart_fraction=ML_PROMETHEUS_RECOVERY;
 base.heat_capacity*=rule.capacity;
 base.heat_dissipation*=rule.cooling;
 if(rule.fuel_capacity>0.f)base.fuel_capacity*=rule.fuel_capacity;
 if(rule.fuel_recharge>0.f)base.fuel_recharge*=rule.fuel_recharge;
 return base;
}
void ml_runtime_reactor(uint32_t entity,uint32_t unit,MlReactorRule rule);
float ml_runtime_meltdown_remaining(uint32_t entity,uint32_t unit);
typedef int (*MlMeltdownAction)(void *context,uint32_t entity,uint32_t unit);
void ml_runtime_meltdowns(MlMeltdownAction action,void *context);
float ml_runtime_utility_cooldown(uint32_t entity,uint32_t unit);

#endif
