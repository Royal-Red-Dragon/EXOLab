/* EXO-45S v0.6.2m: custom short LAS-98 Wwise one-shots.
 * Both clips are native game-bank events built by HellForge from user WAVs.
 * The stock LAS-98 14s/58s PLAY and unreliable STOP events are not posted.
 * Trigger on RISING heat at 70% (sizzle) and 80% (alarm); repeat brief
 * one-shots while above each hysteresis threshold. When heat falls below
 * 69.5% / 75% the scheduler ceases. The final already-playing clip ends
 * naturally in <=~0.93s; no speculative direct Wwise stop/play-ID API.
 * Quasar cooled hiss remains the stock event, unchanged.
 */
#ifndef SCOUT_HEAT_SOUNDS_H
#define SCOUT_HEAT_SOUNDS_H
#include <stdint.h>
#define HS_PACKAGE "somethinglurks/scout031/heat_alert_package"
#define HS_WARN_EVENT_NAME "somethinglurks_scout_heat_warning_pulse"
#define HS_SIZZLE_EVENT_NAME "somethinglurks_scout_heat_sizzle_pulse"
#define HS_COOLED UINT32_C(4149306695)
#define HS_WARN_ON 80.0f
#define HS_WARN_OFF 75.0f
#define HS_SIZZLE_ON 70.0f
#define HS_SIZZLE_OFF 69.5f
/* Must be >= respective WAV duration; don't stack independent one-shots. */
#define HS_WARN_PERIOD 0.93f   /* 0.90s clip */
#define HS_SIZZLE_PERIOD 0.97f /* 0.93s clip */

static uint32_t hs_entity;
static uint8_t hs_warn_active, hs_sizzle_active, hs_had_heat;
static float hs_warn_delay, hs_sizzle_delay, hs_bank_poll_clock;
static uint64_t hs_bank_hash;
static int hs_bank_status=-1;
static uint32_t hs_warn_event, hs_sizzle_event;

static void hs_poll_bank(HfMod* mod,float dt){
 if(hs_bank_status==HF_PACKAGE_RESIDENT)return;
 hs_bank_poll_clock+=dt;
 if(hs_bank_poll_clock<1.30f)return;
 hs_bank_poll_clock=0.f;
 const HfApi* api=HF_API(mod);
 if(!hs_bank_hash)hs_bank_hash=api->resource_hash(HS_PACKAGE);
 int status=api->load_package(mod,hs_bank_hash);
 if(status!=hs_bank_status){
  api->log(mod,"EXOLAB SCOUT HEAT BANK: package=%016llx status=%d previous=%d",
   (unsigned long long)hs_bank_hash,status,hs_bank_status);
  hs_bank_status=status;
 }
}
static int hs_post(HfMod* mod,uint32_t event,const char* reason){
 if(ss_active_entity && ss_unit && hs_bank_status==HF_PACKAGE_RESIDENT)
  return sj_post(mod,ss_active_entity,ss_unit,event,reason);
 return 0;
}
static void hs_stop_existing(HfMod* mod,const char* context){
 if(hs_warn_active||hs_sizzle_active)
  HF_API(mod)->log(mod,"EXOLAB SCOUT HEAT AUDIO: stop scheduling reason=%s warning=%u sizzle=%u (last native one-shot expires <=0.93s)",
    context,(unsigned)hs_warn_active,(unsigned)hs_sizzle_active);
 hs_warn_active=0;
 hs_sizzle_active=0;
 hs_warn_delay=0.f;
 hs_sizzle_delay=0.f;
}
static void hs_clear_state(void){
 hs_entity=0;hs_warn_active=hs_sizzle_active=hs_had_heat=0;
 hs_warn_delay=hs_sizzle_delay=0.f;
}
static void hs_tick(HfMod* mod,float dt,void* unused){
 (void)unused;
 if(dt<=0.f || dt>.3f)return;
 hs_poll_bank(mod,dt);
 if(nm_current<0 || nm_current>=NR_MAX || !ss_unit || nm_heartbeat_age>.30f){
  hs_stop_existing(mod,"no_local_scout");hs_clear_state();return;
 }
 NmState* n=&nm_states[nm_current];
 if(!n->initialized || n->entity!=ss_active_entity){
  hs_stop_existing(mod,"invalid_scout");hs_clear_state();return;
 }
 if(hs_entity!=n->entity){
  hs_stop_existing(mod,"switch_scout");
  hs_clear_state();hs_entity=n->entity;
 }
 const float heat=n->heat;
 if(heat>0.50f)hs_had_heat=1;
 if(heat>=HS_SIZZLE_ON && !hs_sizzle_active){
  hs_sizzle_active=1;hs_sizzle_delay=0.f;
  HF_API(mod)->log(mod,"EXOLAB SCOUT HEAT AUDIO: SIZZLE ON at rising heat=%.1f",(double)heat);
 }else if(heat<HS_SIZZLE_OFF && hs_sizzle_active){
  hs_sizzle_active=0;hs_sizzle_delay=0.f;
  HF_API(mod)->log(mod,"EXOLAB SCOUT HEAT AUDIO: SIZZLE OFF heat=%.1f (no new pulses; current pulse ends naturally)",(double)heat);
 }
 if(heat>=HS_WARN_ON && !hs_warn_active){
  hs_warn_active=1;hs_warn_delay=0.f;
  HF_API(mod)->log(mod,"EXOLAB SCOUT HEAT AUDIO: WARNING ON at rising heat=%.1f",(double)heat);
 }else if(heat<HS_WARN_OFF && hs_warn_active){
  hs_warn_active=0;hs_warn_delay=0.f;
  HF_API(mod)->log(mod,"EXOLAB SCOUT HEAT AUDIO: WARNING OFF heat=%.1f (no new pulses; current pulse ends naturally)",(double)heat);
 }
 if(hs_sizzle_active){
  hs_sizzle_delay-=dt;
  if(hs_sizzle_delay<=0.f){
   if(!hs_sizzle_event)hs_sizzle_event=hf_wwise_id(HS_SIZZLE_EVENT_NAME);
   if(hs_post(mod,hs_sizzle_event,"reactor_heat_custom_sizzle_pulse")){
    hs_sizzle_delay=HS_SIZZLE_PERIOD;
    HF_API(mod)->log(mod,"EXOLAB SCOUT HEAT AUDIO: SIZZLE PULSE heat=%.1f event=%u",(double)heat,hs_sizzle_event);
   }else hs_sizzle_delay=0.30f;
  }
 }
 if(hs_warn_active){
  hs_warn_delay-=dt;
  if(hs_warn_delay<=0.f){
   if(!hs_warn_event)hs_warn_event=hf_wwise_id(HS_WARN_EVENT_NAME);
   if(hs_post(mod,hs_warn_event,"reactor_heat_custom_warning_pulse")){
    hs_warn_delay=HS_WARN_PERIOD;
    HF_API(mod)->log(mod,"EXOLAB SCOUT HEAT AUDIO: WARNING PULSE heat=%.1f event=%u",(double)heat,hs_warn_event);
   }else hs_warn_delay=0.30f;
  }
 }
 if(hs_had_heat && heat<=.05f){
  hs_had_heat=0;
  if(ss_active_entity&&ss_unit)
   (void)sj_post(mod,ss_active_entity,ss_unit,HS_COOLED,"reactor_heat_fully_cooled");
 }
}
static void hs_mission_end(HfMod* mod,const HfStateEvent* ev,void* unused){
 (void)ev;(void)unused;
 hs_stop_existing(mod,"mission_end");hs_clear_state();
 hs_bank_status=-1;hs_bank_hash=0;hs_bank_poll_clock=0.f;
}
#endif
