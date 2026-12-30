#ifndef EXOLAB_PILOT_SFX_H
#define EXOLAB_PILOT_SFX_H
#include "ml_pilot_audio.h"

static const char *const ml_pilot_sfx_names[ML_CUE_COUNT]={
 [ML_CUE_HULL_50]="hull_50.wav",[ML_CUE_HULL_25]="hull_25.wav",
 [ML_CUE_HULL_10]="hull_10.wav",[ML_CUE_HULL_HIT]="hull_major_hit.wav",
 [ML_CUE_HEAT_WARNING]="heat_warning_loop.wav",[ML_CUE_HEAT_CRITICAL]="heat_critical_loop.wav",
 [ML_CUE_COOLDOWN]="overheat_cooldown_loop.wav",
 [ML_CUE_FUEL_EMPTY_1]="fuel_depleted_1.wav",[ML_CUE_FUEL_EMPTY_2]="fuel_depleted_2.wav",
 [ML_CUE_FUEL_EMPTY_3]="fuel_depleted_3.wav",[ML_CUE_FUEL_CHARGE]="fuel_recharge.wav",
 [ML_CUE_ACTIVATE_1]="first_activation_1.wav",
 [ML_CUE_ACTIVATE_2]="first_activation_2.wav",
 [ML_CUE_ACTIVATE_3]="first_activation_3.wav",
 [ML_CUE_ACTIVATE_4]="first_activation_4.wav",
 [ML_CUE_ACTIVATE_5]="first_activation_5.wav",
 [ML_CUE_ACTIVATE_6]="first_activation_6.wav",
 [ML_CUE_ACTIVATE_7]="first_activation_7.wav",
 [ML_CUE_ACTIVATE_8]="first_activation_8.wav",
 [ML_CUE_ACTIVATE_9]="first_activation_9.wav",
 [ML_CUE_ACTIVATE_10]="first_activation_10.wav",
 [ML_CUE_REENTER]="reenter_greeting.wav",
 [ML_CUE_REENTER_2]="reenter_greeting_2.wav",
 [ML_CUE_REENTER_3]="reenter_greeting_3.wav",
 [ML_CUE_REENTER_4]="reenter_greeting_4.wav",
 [ML_CUE_REENTER_5]="reenter_greeting_5.wav",
 [ML_CUE_REENTER_6]="reenter_greeting_6.wav",
 [ML_CUE_REENTER_7]="reenter_greeting_7.wav",
 [ML_CUE_REENTER_8]="reenter_greeting_8.wav",
 [ML_CUE_REENTER_9]="reenter_greeting_9.wav",
 [ML_CUE_REENTER_10]="reenter_greeting_10.wav",
 [ML_CUE_REENTER_11]="reenter_greeting_11.wav",
 [ML_CUE_REENTER_12]="reenter_greeting_12.wav",
 [ML_CUE_BOOTUP]="bootup_sequence.wav",
 [ML_CUE_DEATH_1]="death_easter_egg_1.wav",
 [ML_CUE_DEATH_2]="death_easter_egg_2.wav",
 [ML_CUE_REENTER_EGG]="reenter_easter_egg.wav",
 [ML_CUE_COOLANT]="exolab_mech_coolant_flush_burst.wav",
 [ML_CUE_LOCKING]="Target_Locking_Loop.wav",[ML_CUE_LOCKED]="Target_Locked_Loop.wav",
 [ML_CUE_LOST]="Target_Lost.wav",[ML_CUE_SWARM_A]="exolab_multi-target_locked_1.wav",
 [ML_CUE_SWARM_B]="exolab_multi-target_locked_2.wav"
};
typedef struct MlPilotSfxMount {uint32_t entity,unit;} MlPilotSfxMount;
static MlPilotSfxMount ml_pilot_sfx_seen[96];
static unsigned ml_pilot_sfx_seen_next,ml_pilot_sfx_fuel_variant;
static uint32_t ml_pilot_sfx_rng;
static MlPilotSfxMount ml_pilot_sfx_dead;
static unsigned char ml_pilot_sfx_available[ML_CUE_COUNT];
static struct MlPilotSfxState {
 MlPilotSfxMount mount;
 MlHudHp hull;
 float heat,fuel,max_fuel;
 unsigned warning,critical,sizzle,recharging;
} ml_pilot_sfx;

static void ml_pilot_sfx_init(HfMod *mod){
 unsigned loaded=0;
 if(g_sfx_root[0])for(unsigned i=0;i<ML_CUE_COUNT;i++){
  char path[ML_PATH];
  ml_copy(path,sizeof path,g_sfx_root);
  if(i<ML_CUE_LOCKING)ml_cat(path,sizeof path,"pilot\\");
  ml_cat(path,sizeof path,ml_pilot_sfx_names[i]);
  ml_pilot_sfx_available[i]=ml_pilot_audio_load((MlPilotCue)i,path)!=0;
  loaded+=ml_pilot_sfx_available[i];
  if(!ml_pilot_sfx_available[i])HF_API(mod)->log(mod,"EXOLAB PILOT SFX: WAV unavailable: %s",ml_pilot_sfx_names[i]);
 }
 const int ready=loaded && ml_pilot_audio_initialize();
 HF_API(mod)->log(mod,"EXOLAB PILOT SFX: loaded %u/%u local WAV cues, playback worker=%s",
                 loaded,(unsigned)ML_CUE_COUNT,ready?"ready":"unavailable");
}
static void ml_pilot_sfx_leave(void){
 for(unsigned i=0;i<ML_CUE_LOCKING;i++)ml_pilot_audio_stop((MlPilotCue)i);
 ml_pilot_sfx=(struct MlPilotSfxState){0};
}
static void ml_pilot_sfx_reset(void){
 ml_pilot_sfx_leave();
 __builtin_memset(ml_pilot_sfx_seen,0,sizeof ml_pilot_sfx_seen);
 ml_pilot_sfx_seen_next=0;
 ml_pilot_sfx_dead=(MlPilotSfxMount){0};
}
enum { ML_PILOT_EASTER_EGG_ODDS=50 };

static uint32_t ml_pilot_sfx_random(uint32_t entity){
 if(!ml_pilot_sfx_rng){
  ml_pilot_sfx_rng=entity^(uint32_t)(ml_coop_clock*1000.f)^UINT32_C(0x3b3dabf5);
  if(!ml_pilot_sfx_rng)ml_pilot_sfx_rng=1;
 }
 uint32_t next=ml_pilot_sfx_rng;
 next^=next<<13;next^=next>>17;next^=next<<5;
 return ml_pilot_sfx_rng=next;
}

static void ml_pilot_sfx_voice(MlPilotCue first,unsigned count,uint32_t entity){
 unsigned start=ml_pilot_sfx_random(entity)%count;
 for(unsigned i=0;i<count;i++){
  const MlPilotCue cue=(MlPilotCue)(first+(start+i)%count);
  if(ml_pilot_sfx_available[cue]){
   ml_pilot_audio_start(cue,0);
   return;
  }
 }
}

static void ml_pilot_sfx_board(uint32_t entity,uint32_t unit){
 for(unsigned i=0;i<sizeof ml_pilot_sfx_seen/sizeof *ml_pilot_sfx_seen;i++){
  if(ml_pilot_sfx_seen[i].entity!=entity || ml_pilot_sfx_seen[i].unit!=unit)continue;
  if(ml_pilot_sfx_random(entity)%ML_PILOT_EASTER_EGG_ODDS==0 &&
     ml_pilot_sfx_available[ML_CUE_REENTER_EGG])
   ml_pilot_audio_start(ML_CUE_REENTER_EGG,0);
  else ml_pilot_sfx_voice(ML_CUE_REENTER,12,entity);
  return;
 }
 ml_pilot_sfx_seen[ml_pilot_sfx_seen_next]=(MlPilotSfxMount){entity,unit};
 ml_pilot_sfx_seen_next=(ml_pilot_sfx_seen_next+1)%(sizeof ml_pilot_sfx_seen/sizeof *ml_pilot_sfx_seen);
 ml_pilot_audio_start(ML_CUE_BOOTUP,0);
 ml_pilot_sfx_voice(ML_CUE_ACTIVATE_1,10,entity);
}

static void ml_pilot_sfx_death(uint32_t entity){
 ml_pilot_sfx_dead=ml_pilot_sfx.mount;
 ml_pilot_sfx_leave();
 if(ml_pilot_sfx_random(entity)%ML_PILOT_EASTER_EGG_ODDS==0)
  ml_pilot_sfx_voice(ML_CUE_DEATH_1,2,entity);
}

static void ml_pilot_sfx_kill(HfMod *mod,const HfKillEvent *event,void *user){
 (void)mod;(void)user;
 if(event && ml_pilot_sfx.mount.unit && event->victim==ml_pilot_sfx.mount.entity)
  ml_pilot_sfx_death(event->victim);
}

static void ml_pilot_sfx_set(MlPilotCue cue,unsigned *active,unsigned wanted,int loop){
 if(*active==wanted)return;
 *active=wanted;
 if(wanted)ml_pilot_audio_start(cue,loop);
 else ml_pilot_audio_stop(cue);
}
static void ml_pilot_sfx_health(MlHudHp previous,MlHudHp hull){
 if(!hull.maximum || previous.maximum!=hull.maximum || hull.current>=previous.current)return;
 unsigned now=100u*hull.current, before=100u*previous.current;
 unsigned max=hull.maximum;
 MlPilotCue cue=ML_CUE_COUNT;
 if(now<10u*max && before>=10u*max)cue=ML_CUE_HULL_10;
 else if(now<25u*max && before>=25u*max)cue=ML_CUE_HULL_25;
 else if(now<50u*max && before>=50u*max)cue=ML_CUE_HULL_50;
 else if(before-now>=15u*max)cue=ML_CUE_HULL_HIT;
 if(cue!=ML_CUE_COUNT)ml_pilot_audio_start(cue,0);
}
static void ml_pilot_sfx_tick(const MlSnapshot *pilot,int piloting){
 MlCombatHud hud;
 MlHudHp hull={0};
 if(piloting && ml_combat_snapshot(&hud) && hud.unit==pilot->unit)hull=hud.hull;
 if(piloting && (hull.maximum && !hull.current)){
  if(ml_pilot_sfx.mount.entity==pilot->entity && ml_pilot_sfx.mount.unit==pilot->unit)
   ml_pilot_sfx_death(pilot->entity);
  return;
 }
 if(!piloting){
  if(ml_pilot_sfx.mount.unit)ml_pilot_sfx_leave();
  return;
 }
 if(ml_pilot_sfx_dead.entity==pilot->entity && ml_pilot_sfx_dead.unit==pilot->unit)return;
 int same=ml_pilot_sfx.mount.entity==pilot->entity && ml_pilot_sfx.mount.unit==pilot->unit;
 if(!same){
  ml_pilot_sfx_leave();
  ml_pilot_sfx.mount=(MlPilotSfxMount){pilot->entity,pilot->unit};
  ml_pilot_sfx.heat=pilot->heat;
  ml_pilot_sfx.fuel=pilot->fuel;
  ml_pilot_sfx.max_fuel=pilot->max_fuel;
  ml_pilot_sfx_board(pilot->entity,pilot->unit);
 }
 if(hull.maximum){
  ml_pilot_sfx_health(ml_pilot_sfx.hull,hull);
  ml_pilot_sfx.hull=hull;
 }
 const unsigned critical=(pilot->flags&ML_FLAG_OVERHEAT)!=0;
 const unsigned warning=!critical && pilot->max_heat>0.f && pilot->heat>pilot->max_heat*.5f;
 const unsigned sizzle=critical && pilot->heat<ml_pilot_sfx.heat;
 const unsigned has_fuel=pilot->max_fuel>0.f && pilot->max_fuel==ml_pilot_sfx.max_fuel;
 if(has_fuel && ml_pilot_sfx.fuel>0.f && pilot->fuel<=0.f){
  MlPilotCue cue=(MlPilotCue)(ML_CUE_FUEL_EMPTY_1+ml_pilot_sfx_fuel_variant++%3u);
  ml_pilot_audio_start(cue,0);
 }
 ml_pilot_sfx_set(ML_CUE_HEAT_WARNING,&ml_pilot_sfx.warning,warning,1);
 ml_pilot_sfx_set(ML_CUE_HEAT_CRITICAL,&ml_pilot_sfx.critical,critical,1);
 ml_pilot_sfx_set(ML_CUE_COOLDOWN,&ml_pilot_sfx.sizzle,sizzle,1);
 ml_pilot_sfx_set(ML_CUE_FUEL_CHARGE,&ml_pilot_sfx.recharging,
                  has_fuel && pilot->fuel<pilot->max_fuel && pilot->fuel>ml_pilot_sfx.fuel,0);
 ml_pilot_sfx.heat=pilot->heat;
 ml_pilot_sfx.fuel=pilot->fuel;
 ml_pilot_sfx.max_fuel=pilot->max_fuel;
}

#endif
