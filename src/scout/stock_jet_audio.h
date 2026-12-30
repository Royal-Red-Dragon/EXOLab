/* EXO-45S v0.6.2b stock jet audio: Solo Silo event trial, OFFLINE-VERIFIED IDs.
 * SOURCE: user HD2SDK LIFT-850/LIFT-860 and M5-11 Solo Silo bank exports.
 * NO live HIRC reading, custom WAVs, custom banks, weapon edits, or F7 scanner.
 * Event mapping is experimental: audio behavior needs real-game verification.
 */
#ifndef SCOUT_STOCK_JET_AUDIO_H
#define SCOUT_STOCK_JET_AUDIO_H
#include <stdint.h>
#include <stddef.h>
#define SJ_PACKAGE "somethinglurks/scout031/stock_jet_banks"
/* Source bank event IDs, not 64-bit resource IDs or Wwise media IDs. */
#define SJ_EV_BOOST_LAUNCH UINT32_C(2071070383) /* Jump boost start; 4 variants */
#define SJ_EV_BOOST_CUT UINT32_C(2197766732) /* Jump boost stop & cooldown */
#define SJ_EV_LIFT_LAUNCH UINT32_C(183304444) /* Hover lift/descent ignition */
#define SJ_EV_LIFT_LAYER UINT32_C(3273320656) /* Hover layered lift: provisional */
#define SJ_EV_LIFT_CUT UINT32_C(631202278) /* Hover lift stop/descent shutdown */
#define SJ_EV_DESCENT_START UINT32_C(553885087) /* Hover descent sustained: provisional */
#define SJ_EV_LANDING UINT32_C(1556107923) /* Shared landing variants */
#define SJ_EV_EMPTY UINT32_C(3741639140) /* Shared no-fuel variations */
#define SJ_EV_FULL UINT32_C(3909356535) /* Shared recharge full alert */
/* Stock Hover HIRC action inspection (offline, SDK17/game 25480438):
 *   553885087: PLAY descent target 391370823
 *   631202278: STOP lift target 462647014 (NOT descent!)
 *   183304444: STOP descent target 391370823 + PLAY lift ignition.
 * Thus touchdown must post the lift/descent ignition event to stop descent.
 * This also plays a short ignition sample; the stock bank has no separate
 * stop-only descent EVENT, so no speculative Wwise API or resource edits.
 *
 * No documented per-event Wwise gain operation is exposed in SDK17. To make
 * the original samples feel fuller on a large chassis, audition three simultaneous
 * voices for START / one-shot SFX only. Keep every STOP posted ONCE. Any event
 * with a Wwise max-instances constraint may limit the reinforcement effect.
 */
/* M5-11 Solo Silo Wwise events mapped offline from user-curated media files.
 * SOLO BOOST (2884857630) plays 3 selected sound variants + extra layer.
 * SOLO LIFT (281865650) starts ignition+loop+other layers. Explicit matching
 * event SOLO_LIFT_STOP (2347017450) stops those Wwise targets. Failure to
 * stop reliably would be a blocker: use v0.6.2a if this is observed.
 */
#define SJ_EV_SILO_BOOST UINT32_C(2884857630)
#define SJ_EV_SILO_LIFT UINT32_C(281865650)
#define SJ_EV_SILO_LIFT_CUT UINT32_C(2347017450)
#define SJ_EV_SILO_FUEL_FULL UINT32_C(2918349182)
#define SJ_SILO_LIFT_TAP_CUT_DELAY 0.38f
#define SJ_THRUSTER_VOICES 3u
#define SJ_ALERT_VOICES 2u
#define SJ_BOOST_CUT_DELAY 0.43f
#define SJ_AUDIO_MAX 128

typedef uint32_t (*SjGetUnitSource)(void*,void*,uint32_t);
typedef uint32_t (*SjGetObject)(void*,uint32_t);
typedef uint32_t (*SjPost)(void*,uint32_t,uint32_t,uint32_t);
typedef struct SjFxState {
 uint32_t entity,unit;
 float boost_remaining,fail_throttle;
 uint8_t boost_pending,lift_layer,descent_layer,fuel_low_seen,full_alerted,silo_lift_active;
 float silo_tap_cut_remaining;
} SjFxState;
static SjFxState sj_audio[NR_MAX];
static int sj_status=-1;
static float sj_poll_clock=0.f;
static uint64_t sj_package_hash=0;
static uint32_t sj_failed_posts=0,sj_notready=0;
/* Use only SDK-provided safe read on mapped global fields and known API
 * entries; NEVER dereference opaque Wwise resource memory. */
static int sj_read(HfMod* mod,uintptr_t ptr,void* out,size_t size){
 if(ptr<0x10000u||ptr>UINTPTR_MAX-size)return 0;
 return HF_API(mod)->read(ptr,out,size)==0;
}
static void sj_poll_package(HfMod* mod,float dt){
 if(sj_status==HF_PACKAGE_RESIDENT)return;
 sj_poll_clock+=dt;
 if(sj_poll_clock<1.5f)return;
 sj_poll_clock=0.f;
 const HfApi* api=HF_API(mod);
 if(!sj_package_hash)sj_package_hash=api->resource_hash(SJ_PACKAGE);
 int v=api->load_package(mod,sj_package_hash);
 if(v!=sj_status){
  api->log(mod,"EXOLAB SCOUT STOCK SFX BANK: id=%016llx status=%d previous=%d",(unsigned long long)sj_package_hash,v,sj_status);
  sj_status=v;
 }
}
static int sj_post(HfMod* mod,uint32_t entity,uint32_t unit,uint32_t event,const char* reason){
 if(!event||sj_status!=HF_PACKAGE_RESIDENT||!nm_resolve(mod,entity,unit)){
  if(sj_notready++<12)HF_API(mod)->log(mod,"EXOLAB SCOUT STOCK SFX SKIP: reason=%s entity=%u event=%u package_status=%d",reason,entity,event,sj_status);
  return 0;
 }
 HfGame* g=hf_global_Game(mod);
 HfWwiseApi* w=hf_global_WwiseApi(mod);
 if(!g||!w)return 0;
 void* world=0;void* post_fn=0;void* source_fn=0;void* object_fn=0;
 if(!sj_read(mod,(uintptr_t)g+0x10F8u,&world,8)||
    !sj_read(mod,(uintptr_t)w+0x338u,&post_fn,8)||
    !sj_read(mod,(uintptr_t)w+0x590u,&source_fn,8)||
    !sj_read(mod,(uintptr_t)w+0x5A0u,&object_fn,8)||
    (uintptr_t)world<0x10000u||(uintptr_t)post_fn<0x10000u||
    (uintptr_t)source_fn<0x10000u||(uintptr_t)object_fn<0x10000u)return 0;
 if(!nm_lookup)return 0;
 void* live=nm_lookup(unit);if(!live)return 0;
 uint32_t source=((SjGetUnitSource)source_fn)(world,live,0u);
 if(source==UINT32_MAX)return 0;
 uint32_t object=((SjGetObject)object_fn)(world,source);
 if(object==UINT32_MAX)return 0;
 uint32_t ret=((SjPost)post_fn)(world,event,object,0u);
 if((!ret || ret==UINT32_MAX) && sj_failed_posts++<3u)
  HF_API(mod)->log(mod,"EXOLAB SCOUT STOCK SFX POST FAILED: reason=%s entity=%u unit=%u event=%u source=%u object=%u return=%u",
   reason,entity,unit,event,source,object,ret);
 return ret!=0u&&ret!=UINT32_MAX;
}
/* Layer native PLAY events only (3x thruster, 2x alerts). Voice reinforcement,
 * not an actual volume-control API: deliberately never repeat stop actions. */
static void sj_play(HfMod* mod,uint32_t entity,uint32_t unit,uint32_t event,
                    const char* reason,unsigned int voices){
 if(voices<1u)voices=1u;
 if(voices>3u)voices=3u;
 for(unsigned int k=0u;k<voices;k++)
  (void)sj_post(mod,entity,unit,event,reason);
}
static SjFxState* sj_slot(int slot,uint32_t entity,uint32_t unit){
 if(slot<0||slot>=NR_MAX)return 0;
 SjFxState* a=&sj_audio[slot];
 if(a->entity!=entity||a->unit!=unit){
  *a=(SjFxState){0};a->entity=entity;a->unit=unit;
 }
 return a;
}
static void sj_launch(HfMod* mod,int slot,uint32_t entity,uint32_t unit,int dodge){
 SjFxState* a=sj_slot(slot,entity,unit);if(!a)return;
 /* Reignition after regen must not inherit stale audio loop flags. */
 if(a->silo_lift_active){
  (void)sj_post(mod,entity,unit,SJ_EV_SILO_LIFT_CUT,"silo_previous_lift_cut");
  a->silo_lift_active=0;
 }
 a->boost_pending=0;a->lift_layer=0;a->descent_layer=0;
 a->full_alerted=0;
 if(dodge){
  sj_play(mod,entity,unit,SJ_EV_SILO_BOOST,"silo_boost_launch",2u);
  a->boost_pending=1;a->boost_remaining=SJ_BOOST_CUT_DELAY;
 }else{
  /* Solo lift is a combined PLAY ignition + sustained engine event. */
  a->silo_lift_active=1;
  a->silo_tap_cut_remaining=SJ_SILO_LIFT_TAP_CUT_DELAY;
  sj_play(mod,entity,unit,SJ_EV_SILO_LIFT,"silo_lift_launch_start",1u);
 }
}
static void sj_lift_burn(HfMod* mod,int slot,uint32_t entity,uint32_t unit){
 SjFxState* a=sj_slot(slot,entity,unit);if(!a||a->lift_layer)return;
 /* Lift ignition also stops the hover descent layer (Wwise 0x0103).
  * Don't send this extra event on the initial ground launch. */
 if(a->descent_layer){
  (void)sj_post(mod,entity,unit,SJ_EV_LIFT_LAUNCH,"descent_to_lift");
  a->descent_layer=0;
 }
 if(!a->silo_lift_active){
  a->silo_lift_active=1;
  sj_play(mod,entity,unit,SJ_EV_SILO_LIFT,"silo_lift_reignite",1u);
 }
 a->silo_tap_cut_remaining=0.f;
 a->lift_layer=1;
}
static void sj_lift_stop(HfMod* mod,int slot,uint32_t entity,uint32_t unit){
 SjFxState* a=sj_slot(slot,entity,unit);if(!a)return;
 if(a->silo_lift_active){
  (void)sj_post(mod,entity,unit,SJ_EV_SILO_LIFT_CUT,"silo_lift_stop");
  a->silo_lift_active=0;a->silo_tap_cut_remaining=0.f;
 }
 a->lift_layer=0;
}
static void sj_descent(HfMod* mod,int slot,uint32_t entity,uint32_t unit){
 SjFxState* a=sj_slot(slot,entity,unit);if(!a||a->descent_layer)return;
 /* Even an unheld short lift tap must stop its Silo loop by descent. */
 if(a->silo_lift_active){
  (void)sj_post(mod,entity,unit,SJ_EV_SILO_LIFT_CUT,"silo_lift_cut_before_descent");
  a->silo_lift_active=0;a->silo_tap_cut_remaining=0.f;
 }
 sj_play(mod,entity,unit,SJ_EV_DESCENT_START,"descent_stabilize_start",SJ_THRUSTER_VOICES);
 a->descent_layer=1;
}
static void sj_descent_stop(HfMod* mod,int slot,uint32_t entity,uint32_t unit){
 SjFxState* a=sj_slot(slot,entity,unit);if(!a||!a->descent_layer)return;
 (void)sj_post(mod,entity,unit,SJ_EV_LIFT_LAUNCH,"dodge_descent_time_limit");
 a->descent_layer=0;
 HF_API(mod)->log(mod,"EXOLAB SCOUT STOCK SFX: bounded dodge descent stopped entity=%u",entity);
}
static void sj_terminate(HfMod* mod,int slot,uint32_t entity,uint32_t unit,int landed){
 SjFxState* a=sj_slot(slot,entity,unit);if(!a)return;
 /* Stop only the actual playing Wwise target! The original lift cut
  * (631202278) targets lift object 462647014, not descent 391370823.
  * The vanilla ignition event (183304444) contains the real stop action for
  * descent 391370823. It will also play a brief lift-ignition transient.
  * Do not double-post either stop event, even when playback is reinforced. */
 if(a->descent_layer){
  (void)sj_post(mod,entity,unit,SJ_EV_LIFT_LAUNCH,"descent_stop_on_ground");
  HF_API(mod)->log(mod,"EXOLAB SCOUT STOCK SFX DESCENT CUT: entity=%u unit=%u event=%u reason=%s",
     entity,unit,SJ_EV_LIFT_LAUNCH,landed?"landed":"reset");
 }
 if(a->silo_lift_active){
  (void)sj_post(mod,entity,unit,SJ_EV_SILO_LIFT_CUT,"silo_lift_stop_on_ground");
  a->silo_lift_active=0;a->silo_tap_cut_remaining=0.f;
 }
 a->lift_layer=0;a->descent_layer=0;
 if(a->boost_pending){
  (void)sj_post(mod,entity,unit,SJ_EV_BOOST_CUT,"boost_stop_early");
  a->boost_pending=0;
 }
 if(landed)sj_play(mod,entity,unit,SJ_EV_LANDING,"touchdown",SJ_THRUSTER_VOICES);
}
static void sj_low_fuel(HfMod* mod,int slot,uint32_t entity,uint32_t unit){
 SjFxState* a=sj_slot(slot,entity,unit);if(!a)return;
 if(a->fail_throttle>0.f)return;
 sj_play(mod,entity,unit,SJ_EV_EMPTY,"insufficient_fuel",SJ_ALERT_VOICES);
 a->fail_throttle=1.20f;
}
/* Fuel full is a one-time alert per partial-capacitor replenishment. */
static void sj_fuel_status(HfMod* mod,int slot,uint32_t entity,uint32_t unit,float fuel,float capacity,int piloted){
 SjFxState* a=sj_slot(slot,entity,unit);if(!a)return;
 /* Capacity is supplied by the active reactor + passives. Do not announce
  * 100 units as full if Expanded Tanks raised the capacity to 150. */
 if(!(capacity>0.f))return;
 if(fuel<capacity-0.01f){a->fuel_low_seen=1;a->full_alerted=0;}
 else if(fuel>=capacity-0.01f && a->fuel_low_seen && !a->full_alerted){
  a->full_alerted=1;a->fuel_low_seen=0;
  if(piloted)sj_play(mod,entity,unit,SJ_EV_SILO_FUEL_FULL,"silo_fuel_full",SJ_ALERT_VOICES);
 }
}
static void sj_tick(HfMod* mod,float dt,void* ignored){
 (void)ignored;
 if(dt<=0.f||dt>.3f)return;
 sj_poll_package(mod,dt);
 for(int i=0;i<NR_MAX;i++){
  SjFxState* a=&sj_audio[i];
  if(a->fail_throttle>0.f){a->fail_throttle-=dt;if(a->fail_throttle<0.f)a->fail_throttle=0.f;}
  if(a->silo_lift_active && !a->lift_layer && a->silo_tap_cut_remaining>0.f){
   a->silo_tap_cut_remaining-=dt;
   if(a->silo_tap_cut_remaining<=0.f){
    (void)sj_post(mod,a->entity,a->unit,SJ_EV_SILO_LIFT_CUT,"silo_lift_short_tap_auto_cut");
    a->silo_lift_active=0;a->silo_tap_cut_remaining=0.f;
   }
  }
  if(a->boost_pending){
   a->boost_remaining-=dt;
   if(a->boost_remaining<=0.f){
    (void)sj_post(mod,a->entity,a->unit,SJ_EV_BOOST_CUT,"boost_auto_cut");
    a->boost_pending=0;
   }
  }
 }
}
static void sj_mission_end(HfMod* mod,const HfStateEvent* e,void* user){
 (void)mod;(void)e;(void)user;
 for(int i=0;i<NR_MAX;i++)sj_audio[i]=(SjFxState){0};
 sj_status=-1;sj_poll_clock=0.f;sj_package_hash=0;
}
#endif
