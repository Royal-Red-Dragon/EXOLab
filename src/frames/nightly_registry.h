/* Scout Nightly SDK17 read-only entity registry. No engine hooks or writes. */
#ifndef SCOUT_NIGHTLY_REGISTRY_H
#define SCOUT_NIGHTLY_REGISTRY_H
#include <stdint.h>
#define NR_MAX 24
static struct {uint32_t entity,unit;uint8_t authority;} nr_scouts[NR_MAX];
static uint32_t nr_count,nr_overflow;
/* Game-thread snapshot for companion pre-mount, resolved only from our own
 * registered spawn events. No scan or game-memory write on the Lua thread. */
static uint32_t nr_launcher_unit;
static float nr_launcher_age;
static void nr_launcher_tick(HfMod*mod,float dt,void*user){
 (void)user;
 if(dt<=0.f||dt>1.f)return;
 nr_launcher_age+=dt;
 if(nr_launcher_age<.20f)return;
 nr_launcher_age=0.f;
 uint32_t found=0;
 HfFn_UnitFromHandle lookup=hf_fn_UnitFromHandle(mod);
 if(lookup){
  for(uint32_t i=nr_count;i>0;i--){
   uint32_t unit=0;
   if(nr_scouts[i-1].entity&&
      scout_entity_unit(mod,nr_scouts[i-1].entity,&unit)&&
      unit&&lookup(unit)) {found=unit;break;}
  }
 }
 __atomic_store_n(&nr_launcher_unit,found,__ATOMIC_RELEASE);
}

static float nr_elapsed;
static void nr_spawn(HfMod* mod,const HfSpawnEvent* ev,void* unused){
 (void)unused;
 if(!ev||!frame_matches_chassis(ev->resource)||!ev->entity)return;
 for(uint32_t i=0;i<nr_count;i++)if(nr_scouts[i].entity==ev->entity)return;
 if(nr_count>=NR_MAX){nr_overflow++;return;}
 uint32_t k=nr_count++;
 nr_scouts[k].entity=ev->entity;
 nr_scouts[k].unit=0;
 __atomic_store_n(&nr_launcher_unit,0u,__ATOMIC_RELEASE);
 nr_scouts[k].authority=(uint8_t)(ev->authority!=0);
 HF_API(mod)->log(mod,"EXOLAB SCOUT NIGHTLY REGISTRY: spawn slot=%u entity=%u authority=%u count=%u",k,ev->entity,(unsigned)ev->authority,nr_count);
}
static void nr_game_loaded(HfMod* mod,HfEvent event,void* userdata){
 (void)event;(void)userdata;
 const HfApi* hf=HF_API(mod);
 hf->log(mod,"EXOLAB SCOUT NIGHTLY SDK17: mapped presence EntityDescriptor=%d UnitFromHandle=%d VehicleMotionUpdate=%d JumppackFlight=%d SetJumppackActive=%d SetVelocity=%d (READ-ONLY)",
 hf_fn_EntityDescriptor(mod)!=0,hf_fn_UnitFromHandle(mod)!=0,hf_fn_VehicleMotionUpdate(mod)!=0,
 hf_fn_JumppackFlight(mod)!=0,hf_fn_SetJumppackActive(mod)!=0,hf_fn_SetVelocity(mod)!=0);
}
static void nr_tick(HfMod* mod,float dt,void* userdata){
 (void)userdata;
 if(dt<=0||dt>1)return;
 nr_elapsed+=dt;
 if(nr_elapsed<10.0f)return;
 nr_elapsed=0;
 const HfApi* hf=HF_API(mod);
 HfFn_EntityDescriptor descriptor=hf_fn_EntityDescriptor(mod);
 HfFn_UnitFromHandle lookup=hf_fn_UnitFromHandle(mod);
 hf->log(mod,"EXOLAB SCOUT NIGHTLY REGISTRY: tracked=%u overflow=%u legacy_active_unit=%u",nr_count,nr_overflow,ss_unit);
 for(uint32_t i=0;i<nr_count;i++){
  uint32_t unit=0;
  int resolved=scout_entity_unit(mod,nr_scouts[i].entity,&unit);
  nr_scouts[i].unit=resolved?unit:0;
  /* Only call UnitFromHandle on a validated, nonzero handle. */
  int alive=0;
  if(unit&&lookup)alive=(lookup(unit)!=0);
  int desc_present=0;
  if(descriptor)desc_present=(descriptor(nr_scouts[i].entity)!=0);
  hf->log(mod,"EXOLAB SCOUT NIGHTLY UNIT: slot=%u entity=%u authority=%u unit=%u resolved=%d unit_live=%d descriptor=%d selected=%d",i,nr_scouts[i].entity,nr_scouts[i].authority,unit,resolved,alive,desc_present,unit!=0&&unit==ss_unit);
 }
}
#endif
