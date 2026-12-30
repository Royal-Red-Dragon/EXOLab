/* Native mobility, reactor telemetry, and HUD for Soldier and Assault frames. */
#ifndef SCOUT_NATIVE_MOBILITY_H
#define SCOUT_NATIVE_MOBILITY_H
#include "../animation_lookup.h"
#include "../core/ml_fallback_heat.h"
#include "../frames/sprint_ramp.h"
#include <stdint.h>

#ifndef NM_WALK
#define NM_WALK 4.0f /* stock Patriot 5.0 m/s, from tuned animation unit */
#endif
#ifndef NM_SPRINT_RAMP_SECONDS
#define NM_SPRINT_RAMP_SECONDS .75f
#endif
#ifndef NM_SPRINT_DECEL_SECONDS
#define NM_SPRINT_DECEL_SECONDS .30f
#endif
#ifndef NM_ASSET_WALK_DIVISOR
#define NM_ASSET_WALK_DIVISOR NM_WALK
#endif
#ifndef NM_MOBILITY_LABEL
#define NM_MOBILITY_LABEL "PATRIOT"
#endif
#ifndef NM_SPRINT
#define NM_SPRINT 2.0f /* stock Soldier 10.0 m/s */
#endif
#define NM_DEFAULT (4.0f/1.5f)
#define NM_PREV_SPRINT (4.0f/1.7f)
#define NM_CAPACITY 100.0f
#define NM_COOL_RATE (100.0f/8.0f)
#define NM_HEAT_GAIN (100.0f/6.0f)
#define NM_COOL_DELAY 1.5f
#define NM_RESTART_HEAT_MAX 50.0f

/* Each state corresponds to a registry entry; generation change resets it. */
typedef struct NmState {
 uint32_t entity,unit,mode,writes,reads,bad_read;
 int32_t variable_index;
 float heat,delay,read_timer;
 float walk_divisor,sprint_divisor;
 float sprint_progress,gait_divisor;
 uint8_t initialized,overheated,blocked,prime_attempted;
} NmState;
static NmState nm_states[NR_MAX];
static int nm_current=-1;
static uint32_t nm_last_unit,nm_last_entity;
static float nm_heartbeat_age=10.0f; /* game thread only */
static uint32_t nm_input_seq,nm_seen_seq;
static uint32_t nm_input_bits,nm_input_reports;

static uint32_t nm_rejects,nm_writes,nm_reads;
static HfFn_UnitAnimationFindVariable nm_find;
static HfFn_UnitAnimationGetVariable nm_get;
static HfFn_UnitAnimationSetVariable nm_set;
static HfFn_UnitFromHandle nm_lookup;
static HfFn_EntityDescriptor nm_descriptor;
static int nm_screen_id,nm_screen_shown;
static uint32_t nm_last_log_code;
static uint32_t nm_log_code;
/* 0 no error, 1 missing mapped APIs, 2 invalid/ambiguous seat or registry,
 * 3 invalid handle, 4 unit/descriptor mismatch, 5 bad animation variable. */
static uint32_t nm_draw_percent=1000,nm_draw_flags,nm_draw_unit;
/* Jump fuel published by jump_jet.h, per currently piloted Scout. */
static uint32_t nm_jet_draw_percent=1000,nm_jet_draw_flags;
static uint8_t nm_in_flight[NR_MAX];
static uint8_t nm_jet_burning[NR_MAX];
/* Escape-menu flag is published by the Lua keyboard/cursor probe. */
static uint32_t nm_menu_visible;
/* SDK 17's MenuStates is the authoritative UI state, unlike the always-visible
 * operating-system cursor. Poll on the game thread, never from the HUD render callback. */
static int nm_menu_known=0;
static void nm_check_game_menu(HfMod* mod){
 HfMenuStates* ui=hf_global_MenuStates(mod);
 if(ui){
  uint32_t presenter=0,depth=0;
  if(HF_API(mod)->read((uintptr_t)ui+offsetof(HfMenuStates,presenter),&presenter,4)==0 &&
     HF_API(mod)->read((uintptr_t)ui+offsetof(HfMenuStates,depth),&depth,4)==0 &&
     depth<=5u && presenter<=10000u){
   __atomic_store_n(&nm_menu_known,1,__ATOMIC_RELEASE);
   uint32_t open=presenter!=0u;
   __atomic_store_n(&nm_menu_visible,open,__ATOMIC_RELEASE);
   return;
  }
 }
 if(nm_menu_known){
  __atomic_store_n(&nm_menu_known,0,__ATOMIC_RELEASE);
  HF_API(mod)->log(mod,"EXOLAB SCOUT HUD MENU: native state unavailable; Escape-key fallback");
 }
}

static uint32_t nm_hud_last_heat=UINT32_MAX,nm_hud_last_jet=UINT32_MAX;
static uint32_t nm_hud_last_heat_flags=UINT32_MAX,nm_hud_last_jet_flags=UINT32_MAX;
static uint32_t nm_hud_last_unit=UINT32_MAX;
static float nm_hud_still_seconds=0.f;
#define NM_HUD_IDLE_HIDE_SECONDS 1.65f

/* Executed by Bingus Lua game/update thread, no Stingray unit lookup.
 * bit0 Shift, bit1 W-forward-only, bit2 keyboard-query reliable,
 * bit3 F7 debug state, bit4 Space jump trigger for native jet controller. Only the game-thread tick writes animation values. */
HF_MOD_EXPORT void scout_native_input(uint32_t bits) {
 __atomic_store_n(&nm_input_bits,bits,__ATOMIC_RELEASE);
 if(!__atomic_load_n(&nm_menu_known,__ATOMIC_ACQUIRE))__atomic_store_n(&nm_menu_visible,(bits & 512u)?1u:0u,__ATOMIC_RELEASE);
 __atomic_add_fetch(&nm_input_seq,1,__ATOMIC_RELEASE);
 __atomic_add_fetch(&nm_input_reports,1,__ATOMIC_RELAXED);
}

static int nm_close(float a,float b){float v=a-b;return v<.09f&&v>-.09f;}
static int nm_expected_for(const NmState *state,float v){
 if(!(v==v&&v>.5f))return 0;
 if(nm_close(v,NM_ASSET_WALK_DIVISOR)||nm_close(v,NM_WALK)||nm_close(v,NM_SPRINT))return 1;
 if(nm_close(v,NM_DEFAULT)||nm_close(v,4.f)||nm_close(v,NM_PREV_SPRINT))return 1;
 /* A previously installed speed modifier is valid only for this exact
  * verified Scout, never because another unit happened to use that value. */
 if(state){
  if((state->walk_divisor>0.f&&nm_close(v,state->walk_divisor))||
     (state->sprint_divisor>0.f&&nm_close(v,state->sprint_divisor))||
     (state->gait_divisor>0.f&&nm_close(v,state->gait_divisor)))return 1;
 }
 return 0;
}
static void nm_publish(uint32_t unit,const NmState* state,int heating) {
 uint32_t permille=0;
 if(state){float heat=state->heat;
  if(heat<0)heat=0;if(heat>100)heat=100;
  permille=(uint32_t)(heat*10.f+.5f);
 }
 __atomic_store_n(&nm_draw_percent,permille,__ATOMIC_RELEASE);
 __atomic_store_n(&nm_draw_unit,unit,__ATOMIC_RELEASE);
 __atomic_store_n(&nm_draw_flags,(uint32_t)(heating?1u:0u)|(state&&state->overheated?2u:0u),__ATOMIC_RELEASE);
}
static void nm_set_number(char* out,uint32_t v) {
 if(v>999)v=999;
 out[0]=(char)('0'+(v/100)%10);
 out[1]=(char)('0'+(v/10)%10);
 out[2]=(char)('0'+v%10);
 out[3]=0;
}
extern int exolab_game_hud_hidden(void);
static int nm_draw(void* user,const HfDraw* d,const HfInput* in,float dt) {
 if(exolab_game_hud_hidden())return !(in && in->closing);
 (void)user;(void)dt;
 if(!d||!d->rect||!d->text||(in&&in->closing) ||
    __atomic_load_n(&nm_menu_visible,__ATOMIC_ACQUIRE))return 0;
 uint32_t unit=__atomic_load_n(&nm_draw_unit,__ATOMIC_ACQUIRE);
 if(!unit)return 0;
 uint32_t value=__atomic_load_n(&nm_draw_percent,__ATOMIC_ACQUIRE);
 uint32_t flags=__atomic_load_n(&nm_draw_flags,__ATOMIC_ACQUIRE);
 float x=(d->width-210.f)*.5f, y=682.f;
 d->rect(x-2,y-2,x+212,y+8,HF_RGBA(16,25,30,165),HF_RGBA(130,162,165,190),1.f);
 d->rect(x,y,x+210,y+6,HF_RGBA(65,76,84,215),0,0);
 /* 0..50% white; >50% orange; full-overheat red latch until <50%. */
 HfColour fill=(flags&2)?HF_RGBA(248,59,49,245):
   (value>500u?HF_RGBA(247,151,60,240):HF_RGBA(236,242,247,240));
 d->rect(x,y,x+210.f*(float)value/1000.f,y+6,fill,0,0);
 static const char prefix[]="HEAT";
 d->text(x,y+24,prefix,12,HF_FACE_BODY,HF_ALIGN_LEFT,HF_RGBA(190,208,211,220));
 char digits[4]; nm_set_number(digits,(value+5)/10);
 d->text(x+165.f,y+24,digits,12,HF_FACE_BODY,HF_ALIGN_LEFT,HF_RGBA(235,240,244,240));
 d->text(x+188.f,y+24,"%",12,HF_FACE_BODY,HF_ALIGN_LEFT,HF_RGBA(235,240,244,240));
 if(flags&1)d->text(d->width*.5f,590.f,"VELOCITY OVERRIDE",18,HF_FACE_TITLE,HF_ALIGN_CENTRE,HF_RGBA(255,62,54,240));
 else if(flags&2)d->text(d->width*.5f,590.f,"HEAT CRITICAL",17,HF_FACE_TITLE,HF_ALIGN_CENTRE,HF_RGBA(255,62,54,240));
 /* Separate propulsion reserve; sprint's existing bar remains untouched. */
 uint32_t jet=__atomic_load_n(&nm_jet_draw_percent,__ATOMIC_ACQUIRE);
 uint32_t jetflags=__atomic_load_n(&nm_jet_draw_flags,__ATOMIC_ACQUIRE);
 float jy=y+63.f;
 d->rect(x-2,jy-2,x+212,jy+8,HF_RGBA(16,25,30,165),HF_RGBA(130,162,165,190),1.f);
 d->rect(x,jy,x+210,jy+6,HF_RGBA(51,70,81,215),0,0);
 HfColour jetfill=(jetflags&2)?HF_RGBA(244,112,69,235):HF_RGBA(92,195,238,235);
 d->rect(x,jy,x+210.f*(float)jet/1000.f,jy+6,jetfill,0,0);
 d->text(x,jy+24,"FUEL",12,HF_FACE_BODY,HF_ALIGN_LEFT,HF_RGBA(190,208,211,220));
 char jetdigits[4];nm_set_number(jetdigits,(jet+5)/10);
 d->text(x+165.f,jy+24,jetdigits,12,HF_FACE_BODY,HF_ALIGN_LEFT,HF_RGBA(235,240,244,240));
 d->text(x+188.f,jy+24,"%",12,HF_FACE_BODY,HF_ALIGN_LEFT,HF_RGBA(235,240,244,240));
 if(jetflags&1)d->text(d->width*.5f,556.f,"JUMP JETS FIRING",16,HF_FACE_TITLE,HF_ALIGN_CENTRE,HF_RGBA(90,210,245,240));

 return 1;
}
static void nm_game_loaded(HfMod* mod,HfEvent e,void* user) {
 (void)e;(void)user;
 nm_find=exolab_animation_find(mod);
 exolab_animation_functions(mod,&nm_get,&nm_set);
 nm_lookup=hf_fn_UnitFromHandle(mod);
 nm_descriptor=hf_fn_EntityDescriptor(mod);
 HF_API(mod)->log(mod,NM_MOBILITY_LABEL " NATIVE SDK17: animation_find=%d animation_get=%d animation_set=%d unit_lookup=%d descriptor=%d (animation optional for resource tracking)",
  nm_find!=0,nm_get!=0,nm_set!=0,nm_lookup!=0,nm_descriptor!=0);
}
static void nm_switch_hud(HfMod* mod,int active) {
 if(!nm_screen_id)return;
 if(active!=nm_screen_shown){
  HF_API(mod)->screen_show(mod,nm_screen_id,active);
  nm_screen_shown=active;
  HF_API(mod)->log(mod,"SOLDIER NATIVE HUD: %s",active?"shown":"hidden");
 }
}
static void nm_auto_hud(HfMod* mod,float dt){
 if(!nm_draw_unit){nm_hud_last_unit=UINT32_MAX;nm_switch_hud(mod,0);return;}
 /* Only one resource HUD may own this pilot. */
 if(sc_ml && sc_ml_last_unit==nm_draw_unit && sc_ml_last_entity){
  nm_switch_hud(mod,0);return;
 }
 if(__atomic_load_n(&nm_menu_visible,__ATOMIC_ACQUIRE)){
  nm_switch_hud(mod,0);
  return;
 }
 uint32_t heat=__atomic_load_n(&nm_draw_percent,__ATOMIC_ACQUIRE);
 uint32_t jets=__atomic_load_n(&nm_jet_draw_percent,__ATOMIC_ACQUIRE);
 uint32_t hf=__atomic_load_n(&nm_draw_flags,__ATOMIC_ACQUIRE);
 uint32_t jf=__atomic_load_n(&nm_jet_draw_flags,__ATOMIC_ACQUIRE);
 if(nm_draw_unit!=nm_hud_last_unit || heat!=nm_hud_last_heat ||
    jets!=nm_hud_last_jet || hf!=nm_hud_last_heat_flags || jf!=nm_hud_last_jet_flags){
  nm_hud_still_seconds=0.f;
  nm_hud_last_unit=nm_draw_unit;nm_hud_last_heat=heat;nm_hud_last_jet=jets;
  nm_hud_last_heat_flags=hf;nm_hud_last_jet_flags=jf;
 }else nm_hud_still_seconds+=dt;
 nm_switch_hud(mod,nm_hud_still_seconds<NM_HUD_IDLE_HIDE_SECONDS || (hf&2u));
}
static int nm_resolve(HfMod* mod,uint32_t entity,uint32_t unit) {
 if(!entity||!unit||!nm_lookup||!nm_descriptor)return 0;
 uint32_t fresh=0;
 if(!scout_entity_unit(mod,entity,&fresh)||fresh!=unit)return 0;
 if(!nm_lookup(unit))return 0;
 uint8_t* descriptor=nm_descriptor(entity);
 if(!descriptor)return 0;
 uint64_t resource=0;
 if(!scout_read(mod,(uintptr_t)descriptor,&resource,8)||!frame_matches_chassis(resource))return 0;
 return 1;
}
static int nm_slot(uint32_t entity,uint32_t unit) {
 int result=-1;
 for(uint32_t i=0;i<nr_count;i++){
  if(nr_scouts[i].entity!=entity)continue;
  if(result>=0)return -1;
  result=(int)i;
 }
 (void)unit;
 return result;
}
static float nm_gait_target(const NmState* s){
 float walk=s->walk_divisor>0.f?s->walk_divisor:NM_WALK;
 float sprint=s->sprint_divisor>0.f?s->sprint_divisor:NM_SPRINT;
 return exolab_sprint_divisor(walk,sprint,s->sprint_progress);
}
static int nm_gait_matches(float a,float b){
 float difference=a-b;
 return difference>-.001f && difference<.001f;
}
static void nm_write(HfMod* mod,NmState* s,uint32_t mode) {
 if(!s||!nm_get||!nm_set||!s->unit||!s->initialized||s->blocked||s->variable_index<0)return;
 if(!nm_resolve(mod,s->entity,s->unit)){nm_rejects++;s->blocked=1;return;}
 /* Validate current state on EVERY write, before modifying engine memory. */
 float current=nm_get(s->unit,s->variable_index);nm_reads++;s->reads++;
 if(!nm_expected_for(s,current)){
  s->blocked=1;s->bad_read++;nm_rejects++;nm_log_code=5;
  HF_API(mod)->log(mod,NM_MOBILITY_LABEL " NATIVE: refused animation write entity=%u unit=%u native_index=%d value=%.3f (unexpected)",s->entity,s->unit,s->variable_index,(double)current);
  return;
 }
 float target=nm_gait_target(s);
 if(!nm_gait_matches(current,target)){
  nm_set(s->unit,s->variable_index,target);s->writes++;nm_writes++;
 }
 s->gait_divisor=target;
 s->mode=mode;
}
#ifdef EXOLAB_ASSAULT_CREW_GAIT
int exolab_assault_crew_gait(uint32_t unit,float *gait,float *walk){
 if(!unit || nm_current<0 || nm_current>=NR_MAX)return 0;
 const NmState *s=&nm_states[nm_current];
 if(s->unit!=unit || !s->initialized || s->blocked || s->variable_index!=EXOLAB_GAIT_INDEX ||
    s->sprint_progress<=0.f || s->gait_divisor<=0.f)return 0;
 *gait=s->gait_divisor;
 *walk=s->walk_divisor>0.f?s->walk_divisor:NM_WALK;
 return 1;
}
#endif
static void nm_reset_gait(HfMod* mod,NmState* s){
 s->sprint_progress=0.f;
 nm_write(mod,s,1);
}
static void nm_tick(HfMod* mod,float dt,void* user) {
 (void)user;
 if(dt<=0||dt>.3f)return;
 nm_check_game_menu(mod);
 /* Lost Lua heartbeat fails closed to walking; no stale keyboard input. */
 uint32_t seq=__atomic_load_n(&nm_input_seq,__ATOMIC_ACQUIRE);
 if(seq!=nm_seen_seq){nm_seen_seq=seq;nm_heartbeat_age=0;}
 else nm_heartbeat_age+=dt;
 float age=nm_heartbeat_age;
 uint32_t keys=__atomic_load_n(&nm_input_bits,__ATOMIC_ACQUIRE);
 int idx=nm_slot(ss_active_entity,ss_unit);
 if(idx>=0&&!nm_resolve(mod,ss_active_entity,ss_unit)){idx=-1;nm_log_code=4;nm_rejects++;}
 if(idx!=nm_current||ss_unit!=nm_last_unit){
  if(nm_current>=0 && nm_current<NR_MAX){
   NmState* former=&nm_states[nm_current];
   if(former->initialized && former->sprint_progress>0.f)nm_reset_gait(mod,former);
  }
  nm_current=idx;nm_last_unit=ss_unit;nm_last_entity=ss_active_entity;
  if(idx>=0){
   NmState* s=&nm_states[idx];
   if(!s->initialized||s->unit!=ss_unit||s->entity!=ss_active_entity){
    s->entity=ss_active_entity;s->unit=ss_unit;s->heat=0.f;s->delay=NM_COOL_DELAY;
    s->overheated=0;s->mode=0;s->reads=s->writes=s->bad_read=0;
    s->sprint_progress=s->gait_divisor=s->walk_divisor=s->sprint_divisor=0.f;
    s->initialized=1;s->blocked=0;s->prime_attempted=0;s->read_timer=.75f;s->variable_index=-1;
   }
   HF_API(mod)->log(mod,"SOLDIER NATIVE: selected slot=%d entity=%u unit=%u heat=%.1f",idx,s->entity,s->unit,(double)s->heat);
   /* SDK18 added validated unit introspection. Read only, after our own
    * descriptor check, to identify whether Patriot's animation pipeline
    * supports a compatible state-machine variable at all. */
   if(nm_resolve(mod,s->entity,s->unit)){
    HfFn_UnitHasAnimationStateMachine has_sm=hf_fn_UnitHasAnimationStateMachine(mod);
    HfFn_UnitHasAnimationBlender has_blender=hf_fn_UnitHasAnimationBlender(mod);
    HfFn_UnitResourceName get_resource=hf_fn_UnitResourceName(mod);
    HF_API(mod)->log(mod,"SOLDIER SDK18 UNIT: resource=%016llx state_machine=%d blender=%d (READ ONLY)",
     (unsigned long long)(get_resource?get_resource(s->unit):0),
     has_sm?has_sm(s->unit):-1,has_blender?has_blender(s->unit):-1);
   }
  }else if(ss_unit){nm_rejects++;nm_log_code=2;}
 }
 if(idx<0){sc_ml_clear_pilot();nm_publish(0,0,0);nm_switch_hud(mod,0);return;}
 NmState* s=&nm_states[idx];
 /* Only bind a verified, current local Scout. The core never touches native
  * motion memory and never receives arbitrary/unvalidated handles. */
 /* Movement failure must NOT unbind the pilot from the framework HUD. */
 int using_ml=s->initialized ? sc_ml_publish_pilot(mod,s->entity,s->unit,dt) : 0;
 if(using_ml){
  MlSnapshot ml_now={0};
  if(sc_ml_snap(s->entity,s->unit,&ml_now)){
   s->heat=ml_now.heat;s->overheated=(ml_now.flags&ML_FLAG_OVERHEAT)!=0;
  }
  nm_switch_hud(mod,0);
 }else if(sc_ml_last_unit)sc_ml_clear_pilot();
 if(!s->initialized||s->blocked){nm_publish(ss_unit,s,0);nm_auto_hud(mod,dt);return;}
 if(!nm_find||!nm_get||!nm_set){
  if(using_ml)sc_ml_set_input(s->entity,s->unit,keys,0,nm_in_flight[idx],nm_jet_burning[idx]);
  nm_publish(ss_unit,s,0);nm_auto_hud(mod,dt);return;
 }
 s->read_timer+=dt;
 if(s->variable_index<0){
  /* The game owns the stock variables. Resolve only the EXOLab gait
   * variable and wait for a verified graph before allowing sprint. */
  if(s->read_timer>=.75f){
   s->read_timer=0.f;
   int index=nm_find(s->unit,EXOLAB_GAIT_VARIABLE);
   if(index==EXOLAB_GAIT_INDEX){
    s->variable_index=index;
    nm_log_code=0;
    HF_API(mod)->log(mod,NM_MOBILITY_LABEL " NATIVE GAIT: entity=%u unit=%u index=%d",
     s->entity,s->unit,index);
    nm_reset_gait(mod,s);
   }else if(nm_log_code!=6){
    nm_log_code=6;
    HF_API(mod)->log(mod,NM_MOBILITY_LABEL " NATIVE GAIT: private variable unavailable (index=%d); using asset walk speed",index);
   }
  }
  if(s->variable_index<0||s->blocked){
   if(using_ml)sc_ml_set_input(s->entity,s->unit,keys,0,nm_in_flight[idx],nm_jet_burning[idx]);
   nm_publish(ss_unit,s,0);nm_auto_hud(mod,dt);return;
  }
 }
 int forward=age<.30f&&(keys&7u)==7u;
 int moving=age<.30f && (keys&4u) && (keys&(32u|64u|128u|256u));
 /* Shift+reliable input+any movement key is the *request*. Runtime still
    enforces forward-only unless Enhanced Actuators set OMNI_SPRINT. */
 int sprint_request=moving && (keys&1u);
 MlSnapshot ml_before={0};
 if(using_ml){
  /* Report active thrust separately from airborne glide; sprint remains
   * physical/verified and charged only after a successful animation write. */
  sc_ml_set_input(s->entity,s->unit,keys,sprint_request,nm_in_flight[idx],nm_jet_burning[idx]);
  if(sc_ml_snap(s->entity,s->unit,&ml_before)){
   s->heat=ml_before.heat;s->overheated=(ml_before.flags&ML_FLAG_OVERHEAT)!=0;
   if(ml_before.walk_speed_mul>0.f)s->walk_divisor=exolab_gait_clamp_divisor(NM_WALK/ml_before.walk_speed_mul);
   if(ml_before.sprint_speed_mul>0.f)s->sprint_divisor=exolab_gait_clamp_divisor(NM_SPRINT*2.f/ml_before.sprint_speed_mul);
  }else using_ml=0;
 }
 /* A normal release at 75% may resume immediately; full overheat latches
  * until the reactor falls below 50%. In shared mode the core owns latch. */
 if(!using_ml && s->overheated && s->heat<NM_RESTART_HEAT_MAX)s->overheated=0;
 int may_start=(s->mode==2)||!s->overheated;
 int running=using_ml ? ((ml_before.flags&ML_FLAG_SPRINTING)!=0)
                      : (forward&&may_start&&s->heat<NM_CAPACITY&&!nm_in_flight[idx]);
 uint32_t mode=running?2u:1u;
 float previous=s->sprint_progress;
 if(running)s->sprint_progress=exolab_sprint_progress(previous,dt,NM_SPRINT_RAMP_SECONDS);
 else if(moving && !nm_in_flight[idx] &&
         (!s->overheated || (ml_before.flags&ML_FLAG_OVERHEAT_OVERRIDE)))
  s->sprint_progress=exolab_sprint_progress(previous,-dt,NM_SPRINT_DECEL_SECONDS);
 else s->sprint_progress=0.f;
 if(s->sprint_progress!=previous || mode!=s->mode)nm_write(mod,s,mode);
 else if(s->read_timer>=.75f){s->read_timer=0;
  float actual=nm_get(s->unit,s->variable_index);nm_reads++;s->reads++;
  if(!nm_expected_for(s,actual)){
   s->blocked=1;nm_rejects++;nm_log_code=5;
   HF_API(mod)->log(mod,NM_MOBILITY_LABEL " NATIVE: unit=%u native_index=%d animation readback invalid: %.3f",s->unit,s->variable_index,(double)actual);
  }else if(!nm_gait_matches(actual,nm_gait_target(s)))nm_write(mod,s,mode);
 }
 if(s->blocked){nm_publish(ss_unit,s,0);nm_auto_hud(mod,dt);return;}
 running=running&&s->mode==2;
 /* A directional or vertical jump is flight, not actuator sprinting. Shift
  * may still be held, but must never accumulate reactor heat in flight. */
 int heating=running&&!nm_in_flight[idx];
 if(using_ml){
  if(heating){
   /* ONE authoritative heat write, only after native motion validated. */
   const int fuel_sprint=(ml_before.flags&ML_FLAG_SPRINT_FUEL)!=0;
   const int paid=fuel_sprint?sc_ml->spend_fuel(s->entity,s->unit,NM_HEAT_GAIN*dt):
                              sc_ml->generate_heat(s->entity,s->unit,NM_HEAT_GAIN*dt);
   if(!paid){
    if(fuel_sprint && ml_before.fuel>0.f)sc_ml->adjust(s->entity,s->unit,0.f,-ml_before.fuel);
    heating=0;nm_reset_gait(mod,s);
   }
  }
  MlSnapshot after={0};
  if(sc_ml_snap(s->entity,s->unit,&after)){
   s->heat=after.heat;s->overheated=(after.flags&ML_FLAG_OVERHEAT)!=0;
   if(s->overheated && heating && !(after.flags&(ML_FLAG_OVERHEAT_OVERRIDE|ML_FLAG_SPRINT_FUEL))){
    heating=0;nm_reset_gait(mod,s);
    HF_API(mod)->log(mod,"SOLDIER MECHLAB REACTOR: HEAT CRITICAL entity=%u unit=%u",s->entity,s->unit);
   }
  }
 }else if(ml_fallback_heat_tick(&s->heat, &s->delay, heating, dt, NM_HEAT_GAIN,
                                 NM_CAPACITY, NM_COOL_DELAY, NM_COOL_RATE)){
  s->overheated=1;
  heating=0;
  nm_reset_gait(mod,s);
  HF_API(mod)->log(mod,"SOLDIER REACTOR: HEAT CRITICAL entity=%u unit=%u",s->entity,s->unit);
 }
 nm_publish(ss_unit,s,heating);nm_auto_hud(mod,dt);
}
/* The registry and stamina slots are mission-scoped: never retain dead entities. */
static void nm_mission_end(HfMod* mod,const HfStateEvent* event,void* user) {
 (void)event;(void)user;
 sc_ml_mission_end();
 nm_switch_hud(mod,0);
 nm_current=-1;nm_last_unit=0;nm_last_entity=0;
 ss_unit=0;ss_active_entity=0;ss_scout_entity=0;
 nr_count=0;nr_overflow=0;
 for(uint32_t i=0;i<NR_MAX;i++){
  nm_in_flight[i]=0;nm_jet_burning[i]=0;
  nr_scouts[i].entity=nr_scouts[i].unit=0;nr_scouts[i].authority=0;
  nm_states[i]=(NmState){0};
 }
 nm_publish(0,0,0);
 nm_hud_last_unit=UINT32_MAX;nm_hud_still_seconds=0.f;
 __atomic_store_n(&nm_menu_known,0,__ATOMIC_RELEASE);
 __atomic_store_n(&nm_menu_visible,0u,__ATOMIC_RELEASE);
 HF_API(mod)->log(mod,"SOLDIER NATIVE: mission ended, registry and reactor heat states cleared");
}
static void nm_init_screen(HfMod* mod) {
 HfScreen hud={0};hud.size=sizeof hud;hud.name="Soldier fallback heat and fuel";
 hud.key=0;hud.flags=0;hud.draw=nm_draw;
 if(HF_API(mod)->size>=offsetof(HfApi,screen_show)+sizeof(void*)&&HF_API(mod)->add_screen){
  nm_screen_id=HF_API(mod)->add_screen(mod,&hud); /* Fallback only: hidden when shared HUD owns pilot. */
 }
 HF_API(mod)->log(mod,"SOLDIER NATIVE SDK17 HUD: screen=%d",nm_screen_id);
}
#endif
