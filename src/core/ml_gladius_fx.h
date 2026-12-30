#pragma once
/* The stock LAS-16 package is per client. Request it once the projectile
   table exists. The loader owns the lifetime and its 90 second timeout. */
#define ML_GLADIUS_PACKAGE UINT64_C(0x6DB0C562C2BC10B3)
static struct MlBoltWatch {int state;unsigned checks,seen;float delay;} ml_bolt_watch;
static unsigned ml_bolt_warning;
static void ml_bolt_inspect(HfMod *mod,const char *stage){
 const HfApi *a=HF_API(mod);
 HfProjectileSettings bolt={0};
 uintptr_t row=ml_gladius_round?a->projectile_row(ml_gladius_round):0;
 int valid=row && !a->read(row,&bolt,sizeof bolt) && bolt.type==ml_gladius_round && bolt.damage==ml_gladius_damage;
 unsigned fault=!valid || !bolt.spawn_effect || !bolt.flight_effect;
 __atomic_store_n(&ml_bolt_warning,fault?2u:(ml_bolt_watch.state<0?1u:0u),__ATOMIC_RELEASE);
 a->log(mod,"EXOLAB GLADIUS FX: %s package=%016llx state=%d bolt=%u verified=%d spawn=%016llx trail=%016llx",
   stage,(unsigned long long)ML_GLADIUS_PACKAGE,ml_bolt_watch.state,ml_gladius_round,valid,
   (unsigned long long)bolt.spawn_effect,(unsigned long long)bolt.flight_effect);
}
static void ml_bolt_tick(HfMod *mod,float dt){
 struct MlBoltWatch *w=&ml_bolt_watch;
 if(!ml_gladius_ready || w->state==HF_PACKAGE_RESIDENT || w->state<0)return;
 if(dt>0.f)w->delay-=dt;
 if(w->delay>0.f)return;
 const int status=HF_API(mod)->load_package(mod,ML_GLADIUS_PACKAGE);
 w->delay=1.f;
 w->checks++;
 if(status==HF_PACKAGE_LOADING && w->checks>100)w->state=-1;
 else w->state=status?status:-1;
 if(w->checks==1 || w->state!=HF_PACKAGE_LOADING)
  ml_bolt_inspect(mod,w->state<0?"request failed or timed out":w->state==HF_PACKAGE_RESIDENT?"resident":"requested");
}
