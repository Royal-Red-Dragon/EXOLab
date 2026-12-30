#include "ml_reactor_rules.h"
#include "ml_passive_rules.h"
#include "ml_climate_rules.h"

#define ML_CAP 96u
#define ML_EPS 0.0001f
#define ML_MIN(a,b) ((a)<(b)?(a):(b))
#define ML_MAX(a,b) ((a)>(b)?(a):(b))
typedef struct MlEffectSlot { uint64_t source; MlModifier value; } MlEffectSlot;
typedef struct MlUnit {
    uint32_t entity, unit, inputs;
    uint32_t active, overheated, plasma_fuel_locked;
    MlFrameSpec spec;
    MlReactorRule reactor;
    MlPassiveRule passives;
    float overheated_seconds;
    int meltdown_pending,meltdown_completed;
    float heat, fuel, heat_idle, fuel_idle;
    MlEffectSlot effects[ML_MAX_MODIFIERS];
} MlUnit;
static MlUnit g_units[ML_CAP];
static MlClimate g_climate;
static uint32_t g_local_entity, g_local_unit;
static int ml_finite(float f) { return f==f && f<=1000000.f && f>=-1000000.f; }
static float ml_clamp(float x,float lo,float hi) {return ML_MAX(lo,ML_MIN(hi,x));}
static float ml_factor(float x) {return ml_finite(x)&&x>0.f?ml_clamp(x,.01f,50.f):1.f;}
static MlUnit *ml_find(uint32_t e,uint32_t u){
    if(!e||!u)return 0;
    for(uint32_t i=0;i<ML_CAP;i++)if(g_units[i].active&&g_units[i].entity==e&&g_units[i].unit==u)return &g_units[i];
    return 0;
}
static void ml_effective(const MlUnit *s, MlSnapshot *v){
    v->entity=s->entity;v->unit=s->unit;
    v->features=s->spec.features;
    v->max_heat=s->spec.max_heat*s->passives.heat_capacity_mul;v->max_fuel=s->spec.max_fuel;
    v->cooling_per_sec=s->spec.cooling_per_sec;
    v->heat_generation_mul=1.f;v->fuel_regen_per_sec=s->spec.fuel_regen_per_sec;
    v->fuel_use_mul=1.f;v->sprint_speed_mul=s->spec.sprint_speed_scale;v->walk_speed_mul=1.f;
    v->flags=s->overheated?ML_FLAG_OVERHEAT:0u;
    v->heat_generation_mul=s->reactor.heat;
    v->sprint_speed_mul*=s->reactor.movement;
    v->walk_speed_mul=s->reactor.movement;
    if(s->reactor.meltdown_seconds>0.f)v->flags|=ML_FLAG_OVERHEAT_OVERRIDE;
    for(uint32_t i=0;i<ML_MAX_MODIFIERS;i++){
        if(!s->effects[i].source)continue;
        const MlModifier *m=&s->effects[i].value;
        v->cooling_per_sec*=ml_factor(m->cooling_mul);
        v->heat_generation_mul*=ml_factor(m->heat_generation_mul);
        v->fuel_regen_per_sec*=ml_factor(m->fuel_regen_mul);
        v->fuel_use_mul*=ml_factor(m->fuel_use_mul);
        v->sprint_speed_mul*=ml_factor(m->sprint_speed_mul);
        v->walk_speed_mul*=ml_factor(m->walk_speed_mul);
        v->max_heat+=m->heat_capacity_add;
        v->max_fuel+=m->fuel_capacity_add;
        if(m->flags&ML_MOD_OMNI_SPRINT)v->flags|=ML_FLAG_OMNI_SPRINT;
    }
    const MlClimateHeat climate=ml_climate_heat(g_climate,s->passives.environmental_insulation);
    v->max_heat*=climate.capacity_mul;
    v->cooling_per_sec*=climate.cooling_mul;
    v->max_heat=ml_clamp(v->max_heat,1.f,100000.f);
    v->max_fuel=ml_clamp(v->max_fuel,0.f,100000.f);
    v->cooling_per_sec=ml_clamp(v->cooling_per_sec,0.f,100000.f);
    v->fuel_regen_per_sec=ml_clamp(v->fuel_regen_per_sec,0.f,100000.f);
    v->heat_generation_mul=ml_clamp(v->heat_generation_mul,.01f,100.f);
    v->fuel_use_mul=ml_clamp(v->fuel_use_mul,.01f,100.f);
    v->sprint_speed_mul=ml_clamp(v->sprint_speed_mul,.01f,100.f);
    v->walk_speed_mul=ml_clamp(v->walk_speed_mul,.01f,100.f);
    v->heat=ml_clamp(s->heat,0.f,v->max_heat);
    v->fuel=ml_clamp(s->fuel,0.f,v->max_fuel);
    if((s->inputs&ML_INPUT_JETS_BURNING)&&(s->spec.features&ML_FEATURE_JETS)&&s->fuel>0.f)
        v->flags|=ML_FLAG_JETS_BURNING;
    uint32_t dir=s->inputs&(ML_FWD|ML_BACK|ML_LEFT|ML_RIGHT);
    if(s->passives.sprint_fuel)v->flags|=ML_FLAG_SPRINT_FUEL;
    if((s->inputs&ML_INPUT_SPRINT)&&(s->spec.features&ML_FEATURE_SPRINT)&&
       !s->meltdown_pending && !s->meltdown_completed &&
       (s->passives.sprint_fuel?v->fuel>ML_EPS:
        ((v->flags&ML_FLAG_OVERHEAT_OVERRIDE)||(!s->overheated&&s->heat<v->max_heat)))&&
       !(s->inputs&ML_INPUT_JETS_ACTIVE)&&
       ((v->flags&ML_FLAG_OMNI_SPRINT)?dir!=0:dir==ML_FWD))
        v->flags|=ML_FLAG_SPRINTING;
}
static int ml_bind_impl(uint32_t entity,uint32_t unit,const MlFrameSpec *spec){
    if(!entity||!unit||!spec||spec->size<sizeof(MlFrameSpec) ||
       !ml_finite(spec->max_heat)||spec->max_heat<=0 ||
       !ml_finite(spec->max_fuel)||spec->max_fuel<0 ||
       !ml_finite(spec->sprint_heat_per_sec)||spec->sprint_heat_per_sec<0.f ||
       !ml_finite(spec->cooling_per_sec)||spec->cooling_per_sec<0.f ||
       !ml_finite(spec->cooling_delay)||spec->cooling_delay<0.f ||
       !ml_finite(spec->fuel_regen_per_sec)||spec->fuel_regen_per_sec<0.f ||
       !ml_finite(spec->fuel_regen_delay)||spec->fuel_regen_delay<0.f ||
       !ml_finite(spec->jets_fuel_per_sec)||spec->jets_fuel_per_sec<0.f ||
       !ml_finite(spec->sprint_speed_scale)||spec->sprint_speed_scale<=0.f ||
       !ml_finite(spec->heat_restart_fraction))return 0;
    MlUnit *s=ml_find(entity,unit);
    if(s) return 1; /* Never reset a live mech's fuel/heat by re-binding. */
    for(uint32_t i=0;i<ML_CAP;i++)if(!g_units[i].active){
        s=&g_units[i];
        /* Reinitialize without CRT. */
        *s=(MlUnit){0};s->entity=entity;s->unit=unit;s->active=1;
        s->reactor=ml_reactor_rule(0);
        s->passives=ml_passive_rule(0);
        s->spec=*spec;s->spec.max_heat=ml_clamp(spec->max_heat,1.f,100000.f);
        s->spec.max_fuel=ml_clamp(spec->max_fuel,0.f,100000.f);
        s->heat=0.f;s->fuel=s->spec.max_fuel;s->heat_idle=s->spec.cooling_delay;
        s->fuel_idle=s->spec.fuel_regen_delay;
        return 1;
    }
    return 0;
}
static void ml_unbind_impl(uint32_t e,uint32_t u){
    MlUnit *s=ml_find(e,u);if(s)*s=(MlUnit){0};
    if(g_local_entity==e&&g_local_unit==u){g_local_entity=0;g_local_unit=0;}
}
static int ml_set_inputs_impl(uint32_t e,uint32_t u,uint32_t flags){
    MlUnit *s=ml_find(e,u);if(!s)return 0;
    s->inputs=flags&(ML_FWD|ML_BACK|ML_LEFT|ML_RIGHT|ML_INPUT_SPRINT|ML_INPUT_JETS_BURNING|ML_INPUT_JETS_ACTIVE);
    return 1;
}
static int ml_set_modifier_impl(uint32_t e,uint32_t u,uint64_t source,const MlModifier *m){
    MlUnit *s=ml_find(e,u);if(!s||!source)return 0;
    int idx=-1;
    for(uint32_t i=0;i<ML_MAX_MODIFIERS;i++)if(s->effects[i].source==source){idx=(int)i;break;}
    if(!m){if(idx>=0)s->effects[idx]=(MlEffectSlot){0};return 1;}
    if(m->size<sizeof(MlModifier)||!ml_finite(m->heat_capacity_add)||!ml_finite(m->fuel_capacity_add))return 0;
    if(idx<0){for(uint32_t i=0;i<ML_MAX_MODIFIERS;i++)if(!s->effects[i].source){idx=(int)i;break;}}
    if(idx<0)return 0;
    MlSnapshot previous={.size=sizeof previous};ml_effective(s,&previous);
    int was_full=previous.max_fuel>0.f && s->fuel>=previous.max_fuel-ML_EPS;
    s->effects[idx].source=source;s->effects[idx].value=*m;
    MlSnapshot snap={.size=sizeof snap};ml_effective(s,&snap);
    s->heat=ml_clamp(s->heat,0.f,snap.max_heat);
    s->fuel=was_full?snap.max_fuel:ml_clamp(s->fuel,0.f,snap.max_fuel);
    return 1;
}
static int ml_get_snapshot_impl(uint32_t e,uint32_t u,MlSnapshot *out){
    MlUnit *s=ml_find(e,u);if(!s||!out||out->size<sizeof(MlSnapshot))return 0;
    ml_effective(s,out);return 1;
}
static int ml_adjust_impl(uint32_t e,uint32_t u,float heat_delta,float fuel_delta){
    MlUnit *s=ml_find(e,u);if(!s||!ml_finite(heat_delta)||!ml_finite(fuel_delta))return 0;
    MlSnapshot v={.size=sizeof v};ml_effective(s,&v);
    if(fuel_delta<0.f&&s->fuel+ML_EPS<-fuel_delta)return 0; /* No partial spend. */
    s->heat=ml_clamp(s->heat+heat_delta,0.f,v.max_heat);
    s->fuel=s->plasma_fuel_locked?0.f:ml_clamp(s->fuel+fuel_delta,0.f,v.max_fuel);
    if(heat_delta>0.f)s->heat_idle=0.f;
    if(fuel_delta<0.f)s->fuel_idle=0.f;
    if(s->heat>=v.max_heat-ML_EPS)s->overheated=1;
    return 1;
}
#include "ml_heat.h"
#include "ml_fuel.h"

static int ml_vent_impl(uint32_t e,uint32_t u,float heat_fraction,float fuel_fraction,MlVentResult *out){
    MlUnit *s=ml_find(e,u);if(!s||!out||out->size<sizeof(MlVentResult)||
       !ml_finite(heat_fraction)||!ml_finite(fuel_fraction)||
       heat_fraction<0.f||heat_fraction>1.f||fuel_fraction<0.f||fuel_fraction>1.f)return 0;
    out->removed_heat=s->heat*heat_fraction;
    out->removed_fuel=s->fuel*fuel_fraction;
    s->heat-=out->removed_heat;
    s->fuel-=out->removed_fuel;
    if(out->removed_fuel>0.f)s->fuel_idle=0.f;
    return 1;
}
int exolab_crate_local_mech(uint32_t *entity,uint32_t *unit){
    if(!ml_find(g_local_entity,g_local_unit))return 0;
    *entity=g_local_entity;
    *unit=g_local_unit;
    return 1;
}

void ml_runtime_plasma_fuel_lock(uint32_t entity,uint32_t unit,int locked){
    MlUnit *s=ml_find(entity,unit);
    if(!s)return;
    s->plasma_fuel_locked=locked!=0;
    if(locked){
        s->fuel=0.f;
        s->fuel_idle=0.f;
        s->inputs&=~ML_INPUT_JETS_BURNING;
    }
}

static void ml_local_pilot_impl(uint32_t e,uint32_t u){
    g_local_entity=e;g_local_unit=u;
}
void ml_runtime_clear_pilot(uint32_t entity,uint32_t unit){
 ml_set_inputs_impl(entity,unit,0);
 if(g_local_entity==entity && g_local_unit==unit)ml_local_pilot_impl(0,0);
}
static const MlRuntimeApi g_api={
    sizeof(MlRuntimeApi), ML_RUNTIME_ABI, ml_bind_impl,ml_unbind_impl,
    ml_set_inputs_impl,ml_set_modifier_impl,ml_get_snapshot_impl,
    ml_adjust_impl,ml_generate_heat_impl,ml_spend_fuel_impl,ml_vent_impl,ml_local_pilot_impl
};
const MlRuntimeApi *mechlab_get_api(uint32_t abi){return abi==ML_RUNTIME_ABI?&g_api:0;}
void ml_runtime_reactor(uint32_t e,uint32_t u,MlReactorRule rule){
    MlUnit *s=ml_find(e,u);
    if(s)s->reactor=rule;
}
void ml_runtime_set_passives(uint32_t e,uint32_t u,MlPassiveRule rules){
    MlUnit *s=ml_find(e,u);
    if(s)s->passives=rules;
}
MlPassiveRule ml_runtime_passives(uint32_t e,uint32_t u){
    MlUnit *s=ml_find(e,u);
    return s?s->passives:ml_passive_rule(0);
}
float ml_runtime_utility_cooldown(uint32_t e,uint32_t u){
    MlUnit *s=ml_find(e,u);
    return s?s->reactor.utility_cooldown:1.f;
}
float ml_runtime_meltdown_remaining(uint32_t e,uint32_t u){
    MlUnit *s=ml_find(e,u);
    if(!s || !s->overheated || s->reactor.meltdown_seconds<=0.f || s->meltdown_completed)return -1.f;
    return ML_MAX(0.f,s->reactor.meltdown_seconds-s->overheated_seconds);
}
void ml_runtime_meltdowns(MlMeltdownAction action,void *context){
    for(uint32_t i=0;i<ML_CAP;i++){
        MlUnit *s=&g_units[i];
        if(s->active && s->meltdown_pending && action(context,s->entity,s->unit)){
            s->meltdown_pending=0;
            s->meltdown_completed=1;
        }
    }
}
static int ml_energy_power(uint32_t e,uint32_t u,MlEnergyPower *out){
    MlUnit *s=ml_find(e,u);
    if(!s || !out || out->size<sizeof *out)return 0;
    out->damage_multiplier=s->reactor.energy_damage*s->passives.energy_damage_mul;
    out->charge_time_multiplier=s->reactor.energy_charge*s->passives.charge_mul;
    out->can_fire=(!s->overheated || s->reactor.meltdown_seconds>0.f) &&
                  !s->meltdown_pending && !s->meltdown_completed;
    return 1;
}
static int ml_energy_commit(uint32_t e,uint32_t u,float heat){
    MlEnergyPower power={.size=sizeof power};
    return ml_energy_power(e,u,&power) && power.can_fire && ml_generate_heat_impl(e,u,heat);
}
static const MlEnergyApi g_energy={sizeof(MlEnergyApi),ML_ENERGY_ABI,ml_energy_power,ml_energy_commit};
const MlEnergyApi *mechlab_get_energy_api(uint32_t abi){return abi==ML_ENERGY_ABI?&g_energy:0;}

void ml_runtime_tick(float dt){
    if(!(dt>0.f&&dt<=.3f))return;
    for(uint32_t i=0;i<ML_CAP;i++){
        MlUnit *s=&g_units[i];if(!s->active)continue;
        MlSnapshot v={.size=sizeof v};ml_effective(s,&v);
        uint32_t was_overheated=s->overheated;
        ml_heat_tick(s,&v,dt);
        if(!s->overheated){
            s->overheated_seconds=0.f;
            s->meltdown_pending=0; /* Cooling also cancels a blast waiting on its package. */
        }
        else if(was_overheated && s->reactor.meltdown_seconds>0.f &&
                !s->meltdown_pending && !s->meltdown_completed){
            s->overheated_seconds+=dt;
            if(s->overheated_seconds>s->reactor.meltdown_seconds+.0001f)s->meltdown_pending=1;
        }
        ml_fuel_tick(s,&v,dt);
    }
}
void ml_runtime_set_climate(MlClimate climate){
    if(g_climate==climate)return;
    g_climate=climate;
    for(uint32_t i=0;i<ML_CAP;i++){
        MlUnit *s=&g_units[i];
        if(!s->active)continue;
        MlSnapshot v={.size=sizeof v};ml_effective(s,&v);
        if(s->heat>=v.max_heat){s->heat=v.max_heat;s->overheated=1;}
    }
}
void ml_runtime_reset(void){
    g_climate=ML_CLIMATE_UNKNOWN;
    for(uint32_t i=0;i<ML_CAP;i++)g_units[i]=(MlUnit){0};
    g_local_entity=g_local_unit=0;
}
void ml_runtime_hud(MlSnapshot *out){
    if(!out)return;
    out->size=sizeof(*out);
    if(!ml_get_snapshot_impl(g_local_entity,g_local_unit,out))out->entity=out->unit=0;
}

