#pragma once
#include "ml_precision_rules.h"
__declspec(dllimport) unsigned long long __stdcall GetTickCount64(void);
/* Register each private damage record with its expected dealer feed. */
static const struct {const uint32_t *id;unsigned feed;} precision_sources[]={
 {&ml_amc_damage,MLA_AMC_FEED}
};
#include "ml_precision_targets.h"
PrecisionTrace exolab_precision_trace(void);
static _Thread_local PrecisionTrace precision_trace;
static _Thread_local PrecisionSample precision_pending;
static uint64_t precision_flash;
static unsigned precision_samples,precision_matches;

void exolab_precision_sample(HfMod *mod,void *hit,void *source,uint32_t damage){
 if(!damage)return;
 unsigned feed=0;
 for(unsigned i=0;i<sizeof precision_sources/sizeof *precision_sources;i++)
  if(*precision_sources[i].id==damage)feed=precision_sources[i].feed;
 if(!feed)return;
 const HfApi *api=HF_API(mod);
 PrecisionSample s={.damage=damage,.feed=feed,.time=GetTickCount64()};
 precision_pending=(PrecisionSample){0};
 if(api->read((uintptr_t)hit+0x20,&s.target,4) ||
    api->read((uintptr_t)source+0x1c,&s.node,4))return;
 if(__atomic_fetch_add(&precision_samples,1,__ATOMIC_RELAXED)<96)
  api->log(mod,"EXOLAB PRECISION sample damage=%u target=%u node=%u",damage,s.target,s.node);
 precision_trace=exolab_precision_trace();
 precision_pending=s;
}
#include "ml_precision_probe.h"
static void precision_apply(HfMod *mod,HfDamageEvent *hit,uint32_t weapon,int feed){
 if(hit->kind || !precision_pending.damage || precision_pending.target!=hit->target)return;
 PrecisionSample s=precision_pending;
 precision_pending=(PrecisionSample){0};
 uint64_t now=GetTickCount64();
 MlTurretEntity enemy;
 if(!weapon || !precision_accept(s,hit->target,feed,now))return;
 void *desc=ml_turret_describe(mod,ml_passive_descriptor,hit->target,&enemy);
 if(!desc)return;
 unsigned index=UINT32_MAX;
 PrecisionTrace trace=precision_trace;
 if(precision_registered(enemy.resource)){
  HfFn_HealthSettings settings=hf_fn_HealthSettings(mod);
  void *config=settings?settings(desc):NULL;
  /* Some hit paths skip the engine lookup. Ask its documented resolver
     directly in that case. A default zone never qualifies. */
  if(config && !trace.calls){
   HfFn_HealthZoneOfNode resolve=hf_fn_HealthZoneOfNode(mod);
   if(resolve)precision_observe(&trace,(uintptr_t)config,(uintptr_t)resolve(0,config,s.node));
  }
  index=precision_index(trace,(uintptr_t)config);
 }
 unsigned tier=precision_tier(enemy.resource,index);
 uint32_t children[5]={0};
 int local=ml_live_arms.chassis && ml_turret_mount_children(mod,ml_live_arms.chassis,children) &&
            (weapon==children[0] || weapon==children[1]);
 int32_t scaled=precision_scale(hit->amount,tier);
 unsigned count=__atomic_fetch_add(&precision_matches,1,__ATOMIC_RELAXED);
 if(count<96 || (tier>1 && count<384))
  HF_API(mod)->log(mod,"EXOLAB PRECISION match target=%u resource=%016llx node=%u feed=%d local=%d amount=%d tier=%u zone=%d calls=%u conflict=%d scaled=%d",
   hit->target,(unsigned long long)enemy.resource,s.node,feed,local,hit->amount,tier,(int)index,precision_trace.calls,trace.conflict,scaled);
 if(local && count<96)precision_capture(mod,s,enemy.resource,enemy.unit);
 if(tier<=P_STANDARD || scaled==hit->amount)return;
 hit->amount=scaled;
 if(local && ml_live_arms.unit)
  __atomic_store_n(&precision_flash,((uint64_t)ml_live_arms.unit<<32)|((now&0x1fffffff)<<3)|tier,__ATOMIC_RELEASE);
}
static void precision_draw(const HfDraw *d,uint32_t unit){
 uint64_t flash=__atomic_load_n(&precision_flash,__ATOMIC_ACQUIRE);
 unsigned tier=flash&7;
 if(tier<2 || tier>4 || (flash>>32)!=unit)return;
 unsigned age=(GetTickCount64()-(flash>>3))&0x1fffffff;
 if(age>=750)return;
 unsigned a=age<=450?255:(750-age)*255/300;
 const char *labels[]={"","","VULNERABLE  2x","CRITICAL  3x","SURGICAL  4x"};
 HfColour ink=tier==4?HF_RGBA(255,101,88,a):tier==3?HF_RGBA(255,188,72,a):
              tier==2?HF_RGBA(110,227,255,a):HF_RGBA(197,210,215,a);
 float x=d->width*.5f,y=d->height*.5f-69.f;
 d->text(x,y,labels[tier],15.f,HF_FACE_TITLE,HF_ALIGN_CENTRE,ink);
}
