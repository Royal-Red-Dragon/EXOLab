#include <assert.h>
#include "../ml_reactor_rules.h"
#include "../ml_passive_rules.h"
#include "../ml_climate_rules.h"

static int detonations,ready;
static int explosion(void *context,uint32_t entity,uint32_t unit){
    (void)context;
    assert(entity==1 && unit==2);
    detonations++;
    return ready;
}
static int close_to(float value,float expected){
    return value>expected-.001f && value<expected+.001f;
}
int main(void){
    const MlRuntimeApi *runtime=mechlab_get_api(ML_RUNTIME_ABI);
    const MlEnergyApi *energy=mechlab_get_energy_api(ML_ENERGY_ABI);
    assert(runtime && energy);
    MlFrameSpec spec={sizeof spec,100,100,0,12.5f,1.5f,12.5f,1.25f,0,2.5f,.5f,ML_FEATURE_SPRINT};
    MlReactorRule prometheus=ml_reactor_rule("somethinglurks.reactor.prometheus");
    assert(runtime->bind(3,4,&spec));
    MlReactorValues fuel_base={.fuel_capacity=100.f,.fuel_recharge=12.f,.heat_capacity=100.f,.heat_dissipation=12.f};
    MlReactorValues fuel=ml_reactor_resources(fuel_base,ml_reactor_rule("somethinglurks.reactor.fuel-cycler"));
    assert(close_to(fuel.fuel_capacity,150.f) && close_to(fuel.fuel_recharge,18.f));
    assert(close_to(fuel.heat_capacity,75.f) && close_to(fuel.heat_dissipation,9.f));
    MlReactorValues values={.restart_fraction=.5f};
    spec.heat_restart_fraction=ml_reactor_resources(values,prometheus).restart_fraction;
    assert(runtime->bind(1,2,&spec));
    ml_runtime_reactor(1,2,prometheus);
    MlEnergyPower power={.size=sizeof power};
    assert(energy->get_power(1,2,&power) && power.can_fire);
    assert(close_to(power.damage_multiplier,1.25f) && close_to(power.charge_time_multiplier,.75f));
    assert(energy->commit_shot(1,2,62.5f) && energy->commit_shot(3,4,100.f));
    assert(!energy->commit_shot(3,4,1.f));
    assert(runtime->set_inputs(1,2,ML_FWD|ML_INPUT_SPRINT));
    MlSnapshot snapshot={.size=sizeof snapshot};
    assert(runtime->get_snapshot(1,2,&snapshot));
    assert((snapshot.flags&(ML_FLAG_SPRINTING|ML_FLAG_OVERHEAT))==(ML_FLAG_SPRINTING|ML_FLAG_OVERHEAT));
    for(int i=0;i<40;i++)ml_runtime_tick(.25f);
    ml_runtime_meltdowns(explosion,0);assert(detonations==0);
    ml_runtime_tick(.25f);
    assert(!energy->commit_shot(1,2,1.f));
    ml_runtime_meltdowns(explosion,0);assert(detonations==1);
    ready=1;
    ml_runtime_meltdowns(explosion,0);ml_runtime_meltdowns(explosion,0);
    assert(detonations==2);

    /* A cooled reactor also cancels a detonation waiting on its package. */
    ml_runtime_reset();
    ready=0;
    assert(runtime->bind(1,2,&spec));
    ml_runtime_reactor(1,2,prometheus);
    assert(runtime->set_inputs(1,2,ML_FWD|ML_INPUT_SPRINT));
    assert(energy->commit_shot(1,2,65.f));
    for(int i=0;i<41;i++)ml_runtime_tick(.25f);
    ml_runtime_meltdowns(explosion,0);assert(detonations==3);
    assert(runtime->adjust(1,2,-2.1f,0.f));
    ml_runtime_tick(.25f);
    ml_runtime_meltdowns(explosion,0);assert(detonations==3);
    assert(energy->get_power(1,2,&power) && power.can_fire);
    ml_runtime_reset();
    assert(runtime->bind(1,2,&spec));
    ml_runtime_reactor(1,2,prometheus);
    assert(energy->commit_shot(1,2,65.f));
    assert(runtime->adjust(1,2,-1.f,0.f));
    ml_runtime_tick(.25f);
    assert(ml_runtime_meltdown_remaining(1,2)>=0.f);
    assert(runtime->adjust(1,2,-1.1f,0.f));
    ml_runtime_tick(.25f);
    assert(ml_runtime_meltdown_remaining(1,2)<0.f);
    assert(energy->commit_shot(1,2,65.f));
    assert(close_to(ml_runtime_meltdown_remaining(1,2),10.f));
    assert(runtime->bind(5,6,&spec));
    MlReactorRule speed=ml_reactor_rule("somethinglurks.reactor.speed-of-liberty");
    ml_runtime_reactor(5,6,speed);
    assert(runtime->get_snapshot(5,6,&snapshot) && close_to(snapshot.walk_speed_mul,1.25f));
    assert(close_to(snapshot.sprint_speed_mul,3.125f));
    MlReactorRule endurance=ml_reactor_rule("somethinglurks.reactor.endurance");
    ml_runtime_reactor(5,6,endurance);
    assert(close_to(ml_runtime_utility_cooldown(5,6),.7f));
    MlPassiveRule thermal=ml_passive_rule("somethinglurks.passive.thermal-buffer");
    MlPassiveRule charge=ml_passive_rule("somethinglurks.passive.optimized-charge-circuitry");
    ml_runtime_set_passives(5,6,ml_passive_merge(thermal,charge));
    assert(runtime->get_snapshot(5,6,&snapshot) && close_to(snapshot.max_heat,130.f));
    assert(energy->get_power(5,6,&power) && close_to(power.charge_time_multiplier,.75f));
    assert(energy->get_power(1,2,&power) && close_to(power.damage_multiplier,1.25f));
    assert(ml_climate_cooling_sample(1.5f,.75f,1.5f)==ML_CLIMATE_COLD);
    assert(ml_climate_cooling_sample(.75f,.75f,1.5f)==ML_CLIMATE_HOT);
    assert(ml_climate_cooling_sample(1.f,.75f,1.5f)==ML_CLIMATE_TEMPERATE);
    assert(ml_climate_cooling_sample(.9f,.75f,1.5f)==ML_CLIMATE_UNKNOWN);

    ml_runtime_reset();
    assert(runtime->bind(3,4,&spec));
    ml_runtime_set_climate(ML_CLIMATE_COLD);
    assert(runtime->get_snapshot(3,4,&snapshot));
    assert(close_to(snapshot.max_heat,75.f) && close_to(snapshot.heat_generation_mul,1.f));
    assert(close_to(snapshot.cooling_per_sec,16.25f));
    const MlPassiveRule insulation=ml_passive_rule("somethinglurks.passive.environmental-insulation");
    ml_runtime_set_passives(3,4,ml_passive_merge(thermal,insulation));
    assert(runtime->get_snapshot(3,4,&snapshot));
    assert(close_to(snapshot.max_heat,113.75f) && close_to(snapshot.heat_generation_mul,1.f));
    assert(close_to(snapshot.cooling_per_sec,16.25f));
    ml_runtime_set_climate(ML_CLIMATE_HOT);
    assert(runtime->get_snapshot(3,4,&snapshot));
    assert(close_to(snapshot.max_heat,169.f) && close_to(snapshot.heat_generation_mul,1.f));
    assert(close_to(snapshot.cooling_per_sec,10.625f));
    ml_runtime_set_passives(3,4,ml_passive_rule(0));
    assert(runtime->get_snapshot(3,4,&snapshot));
    assert(close_to(snapshot.max_heat,130.f) && close_to(snapshot.cooling_per_sec,8.75f));
    assert(runtime->adjust(3,4,95.f,0.f));
    ml_runtime_set_climate(ML_CLIMATE_COLD);
    assert(runtime->get_snapshot(3,4,&snapshot));
    assert(close_to(snapshot.heat,75.f) && (snapshot.flags&ML_FLAG_OVERHEAT));
    ml_runtime_reset();
    assert(runtime->bind(3,4,&spec) && runtime->get_snapshot(3,4,&snapshot));
    assert(close_to(snapshot.max_heat,100.f) && close_to(snapshot.heat_generation_mul,1.f));
    assert(close_to(snapshot.cooling_per_sec,12.5f));

    assert(runtime->adjust(3,4,20.f,0.f));
    ml_runtime_set_climate(ML_CLIMATE_COLD);
    assert(close_to(ml_climate_cooling_delay(ML_CLIMATE_COLD,.03f),.03f));
    ml_runtime_tick(.05f);
    assert(runtime->get_snapshot(3,4,&snapshot) && close_to(snapshot.heat,20.f));
    ml_runtime_tick(.06f);
    assert(runtime->get_snapshot(3,4,&snapshot) && close_to(snapshot.heat,19.025f));

    assert(runtime->adjust(3,4,.975f,0.f));
    ml_runtime_set_climate(ML_CLIMATE_HOT);
    for(int i=0;i<7;i++)ml_runtime_tick(.20f);
    assert(runtime->get_snapshot(3,4,&snapshot) && close_to(snapshot.heat,20.f));
    ml_runtime_tick(.20f);
    assert(runtime->get_snapshot(3,4,&snapshot) && close_to(snapshot.heat,18.25f));
    ml_runtime_reset();
    assert(runtime->bind(1,2,&spec));
    runtime->local_pilot(1,2);
    ml_runtime_plasma_fuel_lock(1,2,1);
    for(unsigned i=0;i<16;i++)ml_runtime_tick(.25f);
    MlSnapshot locked={.size=sizeof locked};
    assert(runtime->get_snapshot(1,2,&locked) && locked.fuel==0.f);
    assert(runtime->adjust(1,2,0.f,10.f));
    assert(runtime->get_snapshot(1,2,&locked) && locked.fuel==0.f);
    assert(!runtime->spend_fuel(1,2,1.f));
    ml_runtime_plasma_fuel_lock(1,2,0);
    for(unsigned i=0;i<4;i++)ml_runtime_tick(.25f);
    assert(runtime->get_snapshot(1,2,&locked) && locked.fuel==0.f);
    ml_runtime_tick(.25f);
    assert(runtime->get_snapshot(1,2,&locked) && locked.fuel>0.f);
    ml_runtime_plasma_fuel_lock(1,2,1);
    runtime->local_pilot(0,0);
    /* Dismount does not cancel an active recharge. The parked hull tick
       releases the lock when charging completes. */
    for(unsigned i=0;i<8;i++)ml_runtime_tick(.25f);
    assert(runtime->get_snapshot(1,2,&locked) && locked.fuel==0.f);
    ml_runtime_plasma_fuel_lock(1,2,0);
    for(unsigned i=0;i<8;i++)ml_runtime_tick(.25f);
    assert(runtime->get_snapshot(1,2,&locked) && locked.fuel>0.f);
    return 0;
}
