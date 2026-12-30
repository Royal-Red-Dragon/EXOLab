/* Experimental EXO-45S => Mech Lab v0.3 resource adapter.
 * Game-thread only. No engine offsets, no motion writes, no state-machine writes.
 * The framework is authoritative for heat/fuel ONLY when bound; otherwise
 * the original Scout v0.6.2m controllers are preserved as an exact fallback.
 */
#ifndef SCOUT_MECHLAB_ADAPTER_H
#define SCOUT_MECHLAB_ADAPTER_H
#include <stdint.h>
#include "../core/ml_reactor_rules.h"
#include "../core/ml_passive_rules.h"
#include "../core/ml_utility_ids.h"

__declspec(dllimport) void* __stdcall GetModuleHandleA(const char*);
__declspec(dllimport) void* __stdcall GetProcAddress(void*,const char*);

typedef const MlRuntimeApi* (*ScMlGetRuntime)(uint32_t);
typedef const MlLoadoutApi* (*ScMlGetLoadout)(uint32_t);
typedef const MlReactorApi* (*ScMlGetReactor)(uint32_t);
static const MlRuntimeApi *sc_ml;
static const MlLoadoutApi *sc_ml_loadout;
static const MlReactorApi *sc_ml_reactor;
static uint8_t sc_ml_reported;
static uint32_t sc_ml_last_entity,sc_ml_last_unit;
#define SC_ML_FRAME_ID "somethinglurks.frame.scout"
#define SC_ML_COOLING_ID "somethinglurks.passive.internal-cooling-matrix"
#define SC_ML_COOLING_SOURCE UINT64_C(0x53434F4F4C4D4154)

static int sc_ml_string_eq(const char*a,const char*b){
 if(!a||!b)return 0;while(*a&&*b){if(*a!=*b)return 0;a++;b++;}
 return *a==0&&*b==0;
}
static int sc_ml_find(HfMod*mod){
 if(sc_ml)return 1;
 void *module=GetModuleHandleA("mechlab.dll");
 if(!module){
  if(!sc_ml_reported){sc_ml_reported=1;HF_API(mod)->log(mod,"EXOLAB SCOUT MECHLAB: framework not loaded; using original local reactor/fuel/HUD");}
  return 0;
 }
 ScMlGetRuntime runtime=(ScMlGetRuntime)GetProcAddress(module,"mechlab_get_api");
 ScMlGetLoadout loadout=(ScMlGetLoadout)GetProcAddress(module,"mechlab_get_loadout_api");
 if(!runtime||!loadout){
  if(sc_ml_reported!=2){sc_ml_reported=2;HF_API(mod)->log(mod,"EXOLAB SCOUT MECHLAB: module present but required runtime/loadout exports missing; fallback enabled");}
  return 0;
 }
 const MlRuntimeApi*r=runtime(ML_RUNTIME_ABI);
 const MlLoadoutApi*l=loadout(ML_LOADOUT_ABI);
 if(!r||!l||r->size<sizeof(MlRuntimeApi)||l->size<sizeof(MlLoadoutApi)||
    !r->bind||!r->get_snapshot||!r->set_inputs||!r->generate_heat||
    !r->spend_fuel||!r->adjust||!r->local_pilot||!r->set_modifier||!l->get_item){
  if(sc_ml_reported!=3){sc_ml_reported=3;HF_API(mod)->log(mod,"EXOLAB SCOUT MECHLAB: incompatible runtime/loadout ABI; original Scout fallback enabled");}
  return 0;
 }
 sc_ml=r;sc_ml_loadout=l;
 ScMlGetReactor get_reactor=(ScMlGetReactor)GetProcAddress(module,"mechlab_get_reactor_api");
 if(get_reactor)sc_ml_reactor=get_reactor(ML_REACTOR_ABI);
 HF_API(mod)->log(mod,"EXOLAB SCOUT MECHLAB: runtime v%u + saved loadout API v%u resolved; shared resources ready",
  r->abi,l->abi);
 return 1;
}
static int sc_ml_snap(uint32_t entity,uint32_t unit,MlSnapshot *out){
 if(!sc_ml||!entity||!unit||!out)return 0;
 *out=(MlSnapshot){0};out->size=sizeof(*out);
 return sc_ml->get_snapshot(entity,unit,out);
}
void ml_runtime_clear_pilot(uint32_t entity,uint32_t unit);
static int sc_ml_bind(HfMod*mod,uint32_t entity,uint32_t unit){
 if(!entity||!unit||!sc_ml_find(mod))return 0;
 MlSnapshot snap={0};
 if(sc_ml_snap(entity,unit,&snap))return 1;
 /* The Scout spends its jet fuel and sprint heat only after successful
  * verified movement actions. Core controls cooling/regen and modifiers;
  * automatic heat/fuel charging is ZERO to prevent double consumption. */
 MlFrameSpec spec={0};spec.size=sizeof spec;
 spec.max_heat=100.f;spec.max_fuel=100.f;
 spec.sprint_heat_per_sec=0.f;spec.cooling_per_sec=100.f/8.f;
 spec.cooling_delay=1.5f;spec.fuel_regen_per_sec=100.f/8.f;
 spec.fuel_regen_delay=1.25f;spec.jets_fuel_per_sec=0.f;
 spec.sprint_speed_scale=2.5f;spec.heat_restart_fraction=.5f;
 spec.features=ML_FEATURE_SPRINT|ML_FEATURE_JETS;
 /* Reactor config is sourced from the saved profile before binding;
  * unavailable/invalid add-on data falls back to Standard numbers. */
 char choice[96]={0};
 exolab_instance_item(mod,entity,"reactor.1",choice,sizeof choice);
 MlReactorRule reactor=ml_reactor_rule(0);
 if(sc_ml_reactor&&sc_ml_reactor->size>=sizeof(MlReactorApi)&&sc_ml_reactor->resolve){
  MlReactorValues v={0};v.size=sizeof v;
  if(sc_ml_reactor->resolve(choice,&v)){
   reactor=ml_reactor_rule(choice);
   spec.max_heat=v.heat_capacity;spec.max_fuel=v.fuel_capacity;
   spec.cooling_per_sec=v.heat_dissipation;spec.cooling_delay=v.heat_cooling_delay;
   spec.fuel_regen_per_sec=v.fuel_recharge;spec.fuel_regen_delay=v.fuel_recharge_delay;
   spec.heat_restart_fraction=v.restart_fraction;
  }
 }
 char auxiliary[96]={0};
 exolab_instance_item(mod,entity,"utility.2",auxiliary,sizeof auxiliary);
 if(sc_ml_string_eq(auxiliary,ML_U_ARCTIC))spec.cooling_per_sec*=1.8f;
 if(sc_ml_string_eq(auxiliary,ML_U_MULE))spec.max_fuel*=2.f;
 extern void exolab_tune_frame(HfMod*,uint32_t,MlPassiveRule*,float*,float*,float*);
 MlPassiveRule tuning=ml_passive_rule(0);
 exolab_tune_frame(mod,entity,&tuning,&spec.max_heat,&spec.cooling_per_sec,&spec.max_fuel);
 if(!sc_ml->bind(entity,unit,&spec))return 0;
 ml_runtime_reactor(entity,unit,reactor);
 MlPassiveRule combined=ml_passive_rule(0);
 char chosen[2][96]={{0}};
 const char *slots[2]={"passive.1","passive.2"};
 for(int i=0;i<2;i++){
  if(!exolab_instance_item(mod,entity,slots[i],chosen[i],sizeof chosen[i]))continue;
  /* Do not double-apply the same passive, including legacy profile duplicates. */
  if(i && chosen[0][0] && sc_ml_string_eq(chosen[0],chosen[i])){
   chosen[i][0]=0;continue;
  }
  if(!chosen[i][0] || sc_ml_string_eq(chosen[i],"none"))continue;
  MlPassiveRule rule=ml_passive_rule(chosen[i]);
  combined=ml_passive_merge(combined,rule);
  MlModifier m={0};m.size=sizeof m;
  m.cooling_mul=rule.cooling_mul;
  m.heat_generation_mul=rule.heat_mul;
  m.fuel_regen_mul=rule.fuel_regen_mul;
  m.sprint_speed_mul=rule.sprint_mul;
  m.walk_speed_mul=rule.walk_mul;
  m.heat_capacity_add=rule.heat_capacity_add;
  m.fuel_capacity_add=rule.fuel_capacity_add;
  if(rule.omni_sprint)m.flags|=ML_MOD_OMNI_SPRINT;
  if(!sc_ml->set_modifier(entity,unit,SC_ML_COOLING_SOURCE+(uint64_t)i,&m))
   HF_API(mod)->log(mod,"EXOLAB SCOUT MECHLAB: passive registration FAILED slot=%d entity=%u unit=%u passive=%s",i,entity,unit,chosen[i]);
 }
 combined=ml_passive_merge(combined,tuning);
 ml_runtime_set_passives(entity,unit,combined);
 if(sc_ml_snap(entity,unit,&snap)){
  HF_API(mod)->log(mod,"EXOLAB SCOUT MECHLAB BOUND: entity=%u unit=%u cooling=%.2f/s heat_cap=%.0f fuel_cap=%.0f sprint_mul=%.2f walk_mul=%.2f passives=%s;%s",
   entity,unit,(double)snap.cooling_per_sec,(double)snap.max_heat,(double)snap.max_fuel,
   (double)snap.sprint_speed_mul,(double)snap.walk_speed_mul,chosen[0],chosen[1]);
 }
 return 1;
}
static float sc_ml_seat_recheck;
static void sc_ml_clear_pilot(void){
 if(sc_ml && sc_ml_last_entity && sc_ml_last_unit){
  /* Do not clear another frame's local-pilot HUD while this frame is idle. */
  ml_runtime_clear_pilot(sc_ml_last_entity,sc_ml_last_unit);
 }
 sc_ml_last_entity=sc_ml_last_unit=0;
 sc_ml_seat_recheck=0.f;
}
static int sc_ml_publish_pilot(HfMod*mod,uint32_t e,uint32_t u,float dt){
 if(!sc_ml_bind(mod,e,u))return 0;
 if(e!=sc_ml_last_entity||u!=sc_ml_last_unit){
  sc_ml_clear_pilot();
  sc_ml_last_entity=e;sc_ml_last_unit=u;
  sc_ml_seat_recheck=1.f;
  sc_ml->local_pilot(e,u);
 }else if(sc_ml_seat_recheck>0.f && dt>0.f && dt<=1.f){
  sc_ml_seat_recheck-=dt;
  if(sc_ml_seat_recheck<=0.f){
   /* Republish the verified driver for the core HUD and camera tick.
    * sc_ml_bind above already repairs a missing heat/fuel binding. */
   sc_ml->local_pilot(e,u);
  }
 }
 return 1;
}
static uint32_t sc_ml_input_flags(uint32_t raw,int requested,int airborne,int burning){
 uint32_t f=0;
 if(raw&32u)f|=ML_FWD;
 if(raw&64u)f|=ML_BACK;
 if(raw&128u)f|=ML_LEFT;
 if(raw&256u)f|=ML_RIGHT;
 if(requested)f|=ML_INPUT_SPRINT;
 if(airborne)f|=ML_INPUT_JETS_ACTIVE;
 if(burning)f|=ML_INPUT_JETS_BURNING;
 return f;
}
static int sc_ml_set_input(uint32_t e,uint32_t u,uint32_t raw,int requested,int airborne,int burning){
 return sc_ml&&sc_ml->set_inputs(e,u,sc_ml_input_flags(raw,requested,airborne,burning));
}
static void sc_ml_mission_end(void){
 sc_ml_clear_pilot();
 /* Core performs its own mission-scoped reset. */
}
#endif
