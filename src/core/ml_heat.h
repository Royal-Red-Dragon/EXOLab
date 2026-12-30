#ifndef EXOLAB_RUNTIME_HEAT_H
#define EXOLAB_RUNTIME_HEAT_H

static int ml_generate_heat_impl(uint32_t e,uint32_t u,float base){
    if(!ml_finite(base)||base<0.f)return 0;
    MlUnit *s=ml_find(e,u);if(!s)return 0;
    MlSnapshot v={.size=sizeof v};ml_effective(s,&v);
    return ml_adjust_impl(e,u,base*v.heat_generation_mul,0.f);
}
static void ml_heat_tick(MlUnit *s,const MlSnapshot *v,float dt){
    float recovery=v->max_heat*ml_clamp(s->spec.heat_restart_fraction,.01f,1.f);
    if(s->overheated && s->heat < recovery)s->overheated=0;
    uint32_t run=(v->flags&ML_FLAG_SPRINTING)!=0;
    if(run && !(v->flags&ML_FLAG_SPRINT_FUEL)){
        s->heat=ML_MIN(v->max_heat,s->heat+s->spec.sprint_heat_per_sec*v->heat_generation_mul*dt);
        s->heat_idle=0.f;
        if(s->heat>=v->max_heat-ML_EPS)s->overheated=1;
    }else{
        s->heat_idle+=dt;
        const float delay=ml_climate_cooling_delay(g_climate,s->spec.cooling_delay);
        if(s->heat_idle>=delay)s->heat=ML_MAX(0.f,s->heat-v->cooling_per_sec*dt);
    }
    /* Clear the warning on the tick that crosses the configured recovery point. */
    if(s->overheated && s->heat < recovery)
        s->overheated=0;
}

#endif
