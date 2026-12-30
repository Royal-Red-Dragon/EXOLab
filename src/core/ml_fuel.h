#ifndef EXOLAB_RUNTIME_FUEL_H
#define EXOLAB_RUNTIME_FUEL_H

static int ml_spend_fuel_impl(uint32_t e,uint32_t u,float base){
    if(!ml_finite(base)||base<0.f)return 0;
    MlUnit *s=ml_find(e,u);if(!s)return 0;
    MlSnapshot v={.size=sizeof v};ml_effective(s,&v);
    return ml_adjust_impl(e,u,0.f,-base*v.fuel_use_mul);
}
static void ml_fuel_tick(MlUnit *s,const MlSnapshot *v,float dt){
    if(s->plasma_fuel_locked)return;
    if((s->inputs&ML_INPUT_JETS_ACTIVE)&&(s->spec.features&ML_FEATURE_JETS)){
        /* An airborne frame must not regain fuel during fuel-free glide.
           Explicit adapter spends are used by the Scout's verified lift engine.
           Other frames may use the automatic burn rate below. */
        if((s->inputs&ML_INPUT_JETS_BURNING) && s->spec.jets_fuel_per_sec>0.f){
            float spend=s->spec.jets_fuel_per_sec*v->fuel_use_mul*dt;
            s->fuel=ML_MAX(0.f,s->fuel-spend);
            if(s->fuel==0.f)s->inputs&=~ML_INPUT_JETS_BURNING;
        }
        s->fuel_idle=0.f;
    }else{
        s->fuel_idle+=dt;
        if(s->fuel_idle>=s->spec.fuel_regen_delay)s->fuel=ML_MIN(v->max_fuel,s->fuel+v->fuel_regen_per_sec*dt);
    }
}

#endif
