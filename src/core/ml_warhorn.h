#ifndef ML_WARHORN_H
#define ML_WARHORN_H

#define ML_HORN_START_EVENT "somethinglurks_exolab_warhorn_start"
#define ML_HORN_LOOP_EVENT "somethinglurks_exolab_warhorn_loop"
#define ML_HORN_STOP_EVENT "somethinglurks_exolab_warhorn_stop"
/* Resampled PCM frame counts. HellForge builds one-shot Wwise events. */
#define ML_HORN_START_SECONDS (14712.f/48000.f)
#define ML_HORN_LOOP_SECONDS (210873.f/48000.f)

typedef uint32_t (*MlHornUnitSource)(void *,void *,uint32_t);
typedef uint32_t (*MlHornSourceObject)(void *,uint32_t);
typedef uint32_t (*MlHornPost)(void *,uint32_t,uint32_t,uint32_t);
typedef void (*MlHornStopPlaying)(uint32_t,int32_t,int);
typedef int (*MlHornEventAction)(uint32_t,int,uint64_t,int32_t,int,uint32_t);
typedef int (*MlHornQueryEvent)(uint32_t,uint32_t *,void *);
typedef int (*MlHornLoadBank)(const void *,uint32_t,uint32_t *);
typedef float (*MlHornMaxRadius)(uint64_t);
typedef _Bool (*MlHornEngineReady)(void);
typedef void *(ML_CALL *MlHornForeground)(void);
typedef unsigned long (ML_CALL *MlHornWindowProcess)(void *,unsigned long *);
ML_WIN unsigned long ML_CALL GetCurrentProcessId(void);
ML_WIN int ML_CALL GetModuleHandleExA(unsigned long,const char *,void **);
int exolab_entity_unit(HfMod *,uint32_t,uint64_t,uint32_t *);

/* IdString32("cockpit"), using the same hash as UnitHasNode. */
#define ML_HORN_COCKPIT UINT32_C(0x51c902bf)
uintptr_t exolab_unit_entry(const HfApi*,uintptr_t,size_t,uintptr_t,unsigned,unsigned);
static HfFn_UnitHasNode ml_horn_has_node;
static HfFn_UnitNode ml_horn_get_node;

enum { ML_HORN_CHASSIS, ML_HORN_PILOT, ML_HORN_ROOT };
#define ML_AUDIO_MUZZLE UINT32_C(0x57520abf)
static uint32_t ml_audio_node(HfMod *mod,uint32_t unit,uint32_t name){
 if(!ml_horn_has_node || !ml_horn_get_node){
  ml_horn_has_node=hf_fn_UnitHasNode(mod);
  ml_horn_get_node=hf_fn_UnitNode(mod);
  const HfApi *api=HF_API(mod);
  size_t size=0;
  uintptr_t exe=api->module_base("helldivers2.exe",&size);
  if(exe && size==60719104u){
   uintptr_t table=exe+0x27c8f10u;
   if(!ml_horn_has_node)
    ml_horn_has_node=(HfFn_UnitHasNode)exolab_unit_entry(api,exe,size,table,0x6d0,0x1fe590);
   if(!ml_horn_get_node)
    ml_horn_get_node=(HfFn_UnitNode)exolab_unit_entry(api,exe,size,table,0x6d8,0x1fe5e0);
  }
 }
 if(ml_horn_has_node && ml_horn_get_node && ml_horn_has_node(unit,name))
  return ml_horn_get_node(unit,name);
 return 0;
}
static unsigned ml_horn_route;
static uint32_t ml_horn_avatar;

static void ml_warhorn_player_spawn(HfMod *mod,const HfPlayerEvent *event,void *user){
 (void)mod;(void)user;
 if(event->local)ml_horn_avatar=event->entity;
}

static void ml_warhorn_player_down(HfMod *mod,const HfPlayerEvent *event,void *user){
 (void)mod;(void)user;
 if(event->local)ml_horn_avatar=0;
}

static MlHornStopPlaying ml_horn_stop_playing;
static MlHornEventAction ml_horn_event_action;
static MlHornQueryEvent ml_horn_query_event;
static MlHornLoadBank ml_horn_load_bank;
static MlHornMaxRadius ml_horn_max_radius;
static MlHornEngineReady ml_horn_engine_ready;
static _Alignas(16) char ml_horn_bank_bytes[1024*1024];
static int ml_horn_bank_ready,ml_horn_bank_attempted;
static MlHornForeground ml_horn_foreground;
static MlHornWindowProcess ml_horn_window_process;
static uint32_t ml_horn_start_event,ml_horn_loop_event,ml_horn_stop_event;
static uint32_t ml_horn_unit,ml_horn_voice,ml_horn_object=UINT32_MAX;
static struct MlRemoteHorn {uint32_t unit,voice,object;float remaining;} ml_remote_horns[EXOLAB_SQUAD_SIZE-1];
static float ml_horn_remaining,ml_horn_bank_retry;
static int ml_horn_key_was_down,ml_horn_failed;
static uint32_t ml_horn_radius_object=UINT32_MAX;
static float ml_horn_radius_wait;

static void ml_warhorn_init(HfMod *mod,void *user32){
 (void)mod;
 if(!user32)return;
 ml_horn_foreground=(MlHornForeground)GetProcAddress(user32,"GetForegroundWindow");
 ml_horn_window_process=(MlHornWindowProcess)GetProcAddress(user32,"GetWindowThreadProcessId");
 ml_horn_start_event=hf_wwise_id(ML_HORN_START_EVENT);
 ml_horn_loop_event=hf_wwise_id(ML_HORN_LOOP_EVENT);
 ml_horn_stop_event=hf_wwise_id(ML_HORN_STOP_EVENT);
}

static int ml_warhorn_prepare(HfMod *mod,float dt){
 if(ml_horn_engine_ready && ml_horn_engine_ready())return 1;
 ml_horn_bank_retry-=dt;
 if(ml_horn_bank_retry>0.f)return 0;
 ml_horn_bank_retry=.25f;
 const HfApi *api=HF_API(mod);
 if(!ml_horn_engine_ready){
  void *plugin=GetModuleHandleA("wwise_pluginw64_release.dll");
  if(!plugin){
   HfWwiseApi *wwise=hf_global_WwiseApi(mod);
   void *post=NULL;
   if(wwise && !api->read((uintptr_t)&wwise->post,&post,sizeof post) && post)
    GetModuleHandleExA(6u,(const char *)post,&plugin); /* FROM_ADDRESS | UNCHANGED_REFCOUNT */
  }
  if(plugin){
   ml_horn_stop_playing=(MlHornStopPlaying)GetProcAddress(plugin,
    "?StopPlayingID@SoundEngine@AK@@YAXIHW4AkCurveInterpolation@@@Z");
   ml_horn_event_action=(MlHornEventAction)GetProcAddress(plugin,
    "?ExecuteActionOnEvent@SoundEngine@AK@@YA?AW4AKRESULT@@IW4AkActionOnEventType@12@_KHW4AkCurveInterpolation@@I@Z");
   ml_horn_query_event=(MlHornQueryEvent)GetProcAddress(plugin,
    "?QueryAudioObjectIDs@Query@SoundEngine@AK@@YA?AW4AKRESULT@@IAEAIPEAUAkObjectInfo@@@Z");
   ml_horn_load_bank=(MlHornLoadBank)GetProcAddress(plugin,
    "?LoadBankMemoryCopy@SoundEngine@AK@@YA?AW4AKRESULT@@PEBXIAEAI@Z");
   ml_horn_max_radius=(MlHornMaxRadius)GetProcAddress(plugin,
    "?GetMaxRadius@Query@SoundEngine@AK@@YAM_K@Z");
   ml_horn_engine_ready=(MlHornEngineReady)GetProcAddress(plugin,
    "?IsInitialized@SoundEngine@AK@@YA_NXZ");
  }
 }
 return ml_horn_engine_ready && ml_horn_engine_ready();
}

/* Check the patched bank was registered before playing the horn. */
static int ml_warhorn_query_events(HfMod *mod){
 const uint32_t events[]={ml_horn_start_event,ml_horn_loop_event,ml_horn_stop_event};
 unsigned present=0;
 for(unsigned i=0;i<sizeof events/sizeof events[0];i++){
  uint32_t targets=0;
  int result=ml_horn_query_event(events[i],&targets,NULL);
  HF_API(mod)->log(mod,"EXOLAB WARHORN BANK: event=%u query_result=%d targets=%u",events[i],result,targets);
  if(targets)present++;
 }
 return present==sizeof events/sizeof events[0];
}

static int ml_warhorn_load(HfMod *mod,const char *name){
 char path[ML_PATH];
 ml_copy(path,sizeof path,g_sfx_root);
 ml_cat(path,sizeof path,name);
 int size=ml_read_file(path,ml_horn_bank_bytes,sizeof ml_horn_bank_bytes);
 if(size<8 ||
    ml_horn_bank_bytes[0]!='B' || ml_horn_bank_bytes[1]!='K' ||
    ml_horn_bank_bytes[2]!='H' || ml_horn_bank_bytes[3]!='D'){
  HF_API(mod)->log(mod,"EXOLAB WARHORN BANK: could not read %s",name);
  return 0;
 }
 uint32_t bank=0;
 int result=ml_horn_load_bank(ml_horn_bank_bytes,(uint32_t)size,&bank);
 HF_API(mod)->log(mod,"EXOLAB WARHORN BANK: %s load result=%d bank=%u bytes=%d",
  name,result,bank,size);
 int events_present=ml_horn_query_event?ml_warhorn_query_events(mod):0;
 return events_present||result==1;
}

static int ml_warhorn_check_bank(HfMod *mod){
 if(ml_horn_bank_attempted)return ml_horn_bank_ready;
 ml_horn_bank_attempted=1;
 if(ml_horn_load_bank && g_sfx_root[0]){
  ml_horn_bank_ready=ml_warhorn_load(mod,"exolab_warhorn_gain.bnk");
  if(!ml_horn_bank_ready)ml_horn_bank_ready=ml_warhorn_load(mod,"exolab_warhorn.bnk");
 }
 return ml_horn_bank_ready;
}

static uint32_t ml_audio_post(HfMod *mod,uint32_t unit,uint32_t event,unsigned route,
                              uint32_t socket,uint32_t *emitter_object){
 HfGame *game=hf_global_Game(mod);
 HfWwiseApi *wwise=hf_global_WwiseApi(mod);
 const HfApi *api=HF_API(mod);
 void *world=NULL;
 MlHornUnitSource source_fn=NULL;
 MlHornSourceObject object_fn=NULL;
 MlHornPost post=NULL;
 uint32_t source=UINT32_MAX,object=UINT32_MAX,id=0,emitter=unit,node=0;
 const char *reason="Wwise API unavailable";
 if(!game || !wwise ||
    api->read((uintptr_t)&game->wwise_world,&world,sizeof world) ||
    api->read((uintptr_t)&wwise->unit_source,&source_fn,sizeof source_fn) ||
    api->read((uintptr_t)&wwise->source_object,&object_fn,sizeof object_fn) ||
    api->read((uintptr_t)&wwise->post,&post,sizeof post) ||
    !world || !post)goto report;
 {
  reason="unit source unavailable";
  if(route==ML_HORN_PILOT && !exolab_entity_unit(mod,ml_horn_avatar,
     UINT64_C(0x4D1C334D294DFA97),&emitter))goto report;
  void *live=g_smoke_unit_lookup?g_smoke_unit_lookup(emitter):NULL;
  if(!live || !source_fn || !object_fn)goto report;
  if(socket && route!=ML_HORN_PILOT)node=ml_audio_node(mod,emitter,socket);
  if(node==UINT32_MAX)node=0;
  source=source_fn(world,live,node);
  if(source!=UINT32_MAX)object=object_fn(world,source);
  if(object==UINT32_MAX && node){
   node=0;
   source=source_fn(world,live,node);
   if(source!=UINT32_MAX)object=object_fn(world,source);
  }
  if(source==UINT32_MAX)goto report;
  reason="game object unavailable";
 }
 if(object==UINT32_MAX)goto report;
 id=post(world,event,object,0);
 if(id==UINT32_MAX)id=0;
 if(id && emitter_object)*emitter_object=object;
 if(id && event==ml_horn_start_event && ml_horn_max_radius){
  ml_horn_radius_object=object;
  ml_horn_radius_wait=.12f;
 }
 reason=id?"accepted":"post rejected";
report:
 if(!id && !ml_horn_failed)
  api->log(mod,"EXOLAB WARHORN: event=%u unit=%u (%s)",event,unit,reason);
 return id;
}

static uint32_t ml_warhorn_post(HfMod *mod,uint32_t unit,uint32_t event,unsigned route,uint32_t *object){
 return ml_audio_post(mod,unit,event,route,route==ML_HORN_CHASSIS?ML_HORN_COCKPIT:0,object);
}

int exolab_post_chin_audio(HfMod *mod,uint32_t weapon_unit,uint32_t hull,uint32_t event,int pilot){
 if(!event)return 0;
 if(pilot && ml_audio_post(mod,0,event,ML_HORN_PILOT,0,NULL))return 1;
 if(weapon_unit && ml_audio_post(mod,weapon_unit,event,ML_HORN_CHASSIS,ML_AUDIO_MUZZLE,NULL))return 1;
 return hull && ml_audio_post(mod,hull,event,ML_HORN_ROOT,0,NULL)!=0;
}

int exolab_post_weapon_audio(HfMod *mod,uint32_t unit,uint32_t hull,uint32_t event){
 if(!event)return 0;
 if(unit && ml_warhorn_post(mod,unit,event,ML_HORN_CHASSIS,NULL))return 1;
 return hull && hull!=unit && ml_warhorn_post(mod,hull,event,ML_HORN_CHASSIS,NULL);
}

static void ml_warhorn_stop_voice(uint32_t voice,uint32_t object){
 if(!voice)return;
 int start=0,loop=0;
 if(ml_horn_event_action && object!=UINT32_MAX){
  start=ml_horn_event_action(ml_horn_start_event,0,object,0,4,0);
  loop=ml_horn_event_action(ml_horn_loop_event,0,object,0,4,0);
 }
 if((start!=1 || loop!=1) && ml_horn_stop_playing)ml_horn_stop_playing(voice,0,4);
}


static void ml_warhorn_close(HfMod *mod){
 (void)mod;
 ml_warhorn_stop_voice(ml_horn_voice,ml_horn_object);
 ml_horn_object=UINT32_MAX;
 ml_horn_voice=0;
 ml_horn_unit=0;
 ml_horn_remaining=0.f;
 ml_horn_radius_object=UINT32_MAX;
}

static void ml_warhorn_mission_end(HfMod *mod){
 ml_warhorn_close(mod);
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE-1;i++){
  ml_warhorn_stop_voice(ml_remote_horns[i].voice,ml_remote_horns[i].object);
  ml_remote_horns[i]=(struct MlRemoteHorn){0};
 }
 ml_horn_bank_retry=0.f;
 ml_horn_avatar=0;
}

static void ml_warhorn_step(HfMod *mod,uint32_t unit,int held,float dt,int ready){
 int pressed=held&&!ml_horn_key_was_down;
 ml_horn_key_was_down=held;
 if(ml_horn_unit && unit!=ml_horn_unit)ml_warhorn_close(mod);
 if(!unit)return;
 if(!held){
  if(ml_horn_unit){
   int played=ml_horn_voice!=0;
   ml_warhorn_close(mod);
   if(played)ml_warhorn_post(mod,unit,ml_horn_stop_event,ml_horn_route,NULL);
  }
  return;
 }
 if(pressed){
  ml_horn_unit=unit;
  ml_horn_route=ML_HORN_CHASSIS;
 }
 if(!ready || ml_horn_unit!=unit)return;
 if(ml_horn_radius_object!=UINT32_MAX && (ml_horn_radius_wait-=dt)<=0.f){
  float radius=ml_horn_max_radius(ml_horn_radius_object);
  HF_API(mod)->log(mod,"EXOLAB WARHORN: Wwise emitter=%u max_radius=%.1f m route=%s",
                   ml_horn_radius_object,(double)radius,
                   ml_horn_route==ML_HORN_CHASSIS?"chassis":"pilot");
  ml_horn_radius_object=UINT32_MAX;
 }
 uint32_t voice;
 if(!ml_horn_voice){
  voice=ml_warhorn_post(mod,unit,ml_horn_start_event,ml_horn_route,&ml_horn_object);
  if(!voice && ml_horn_route==ML_HORN_CHASSIS && ml_horn_avatar){
   ml_horn_route=ML_HORN_PILOT;
   voice=ml_warhorn_post(mod,unit,ml_horn_start_event,ml_horn_route,&ml_horn_object);
  }
  ml_horn_remaining=ML_HORN_START_SECONDS;
 }else{
  ml_horn_remaining-=dt;
  if(ml_horn_remaining>0.f)return;
  voice=ml_warhorn_post(mod,unit,ml_horn_loop_event,ml_horn_route,&ml_horn_object);
  ml_horn_remaining=ML_HORN_LOOP_SECONDS;
 }
 if(voice){
  ml_horn_voice=voice;
 }else{
  ml_warhorn_close(mod);
  if(!ml_horn_failed){
   ml_horn_failed=1;
   HF_API(mod)->log(mod,"EXOLAB WARHORN: Wwise could not post on unit=%u",unit);
  }
 }
}

static void ml_warhorn_tick(HfMod *mod,uint32_t unit,int menu_blocked,int held,float dt){
 if(!ml_horn_start_event || !ml_horn_foreground || !ml_horn_window_process)return;
 if(unit && (held || ml_horn_unit)){
  unsigned long process=0;
  void *window=ml_horn_foreground();
  if(window)ml_horn_window_process(window,&process);
  if(process!=GetCurrentProcessId())unit=0;
 }
 int ready=ml_warhorn_prepare(mod,dt>0.f?dt:0.f);
 if(ready && unit && held && !menu_blocked)ready=ml_warhorn_check_bank(mod);
 ml_warhorn_step(mod,menu_blocked?0:unit,held,dt>0.f?dt:0.f,ready);
}

static void ml_warhorn_remote_tick(HfMod *mod,uint32_t local_unit,float dt){
 if(!ml_horn_start_event || !(dt>0.f && dt<=1.f))return;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE-1;i++){
  struct MlRemoteHorn *horn=&ml_remote_horns[i];
  uint32_t unit=0;
  MlCrewPose pose;
  if(!exolab_coop_crew_remote(mod,i,&unit,&pose) || !(pose.flags&ML_CREW_HORN) || unit==local_unit)unit=0;
  if(horn->unit && horn->unit!=unit){
   ml_warhorn_stop_voice(horn->voice,horn->object);
   if(!unit)ml_warhorn_post(mod,horn->unit,ml_horn_stop_event,ML_HORN_ROOT,NULL);
   *horn=(struct MlRemoteHorn){0};
  }
  if(!unit || !ml_warhorn_prepare(mod,dt) || !ml_warhorn_check_bank(mod))continue;
  if(horn->unit && (horn->remaining-=dt)>0.f)continue;
  const uint32_t event=horn->voice?ml_horn_loop_event:ml_horn_start_event;
  horn->remaining=horn->voice?ML_HORN_LOOP_SECONDS:ML_HORN_START_SECONDS;
  horn->unit=unit;
  horn->voice=ml_warhorn_post(mod,unit,event,ML_HORN_ROOT,&horn->object);
 }
}

#define ML_CRATE_RELOAD_EVENT "somethinglurks_exolab_crate_reload_loop"
#define ML_CRATE_COMPLETE_EVENT "somethinglurks_exolab_crate_resupply_complete"
#define ML_CRATE_RELOAD_SECONDS 2.f

static _Alignas(16) char ml_crate_bank_bytes[512*1024];
static int ml_crate_bank_ready;
static uint32_t ml_completion_emitter;
static float ml_completion_radius_wait;

void exolab_crate_audio_diagnostics(HfMod* mod,float dt)
{
 if(ml_completion_radius_wait>0.f && (ml_completion_radius_wait-=dt)<=0.f && ml_horn_max_radius)
  HF_API(mod)->log(mod,"EXOLAB CRATE AUDIO: completion emitter=%u max_radius=%.1f m.",
    ml_completion_emitter,(double)ml_horn_max_radius(ml_completion_emitter));
}

static int ml_crate_prepare_bank(HfMod* mod,float dt)
{
 static int bank_attempted;
 if(!ml_warhorn_prepare(mod,dt))return 0;
 if(!bank_attempted && g_sfx_root[0] && ml_horn_load_bank){
  char path[ML_PATH];
  ml_copy(path,sizeof path,g_sfx_root);
  ml_cat(path,sizeof path,"exolab_crate_reload.bnk");
  int bytes=ml_read_file(path,ml_crate_bank_bytes,sizeof ml_crate_bank_bytes);
  uint32_t bank=0;
  int result=bytes>=8 && ml_crate_bank_bytes[0]=='B' && ml_crate_bank_bytes[1]=='K' &&
      ml_crate_bank_bytes[2]=='H' && ml_crate_bank_bytes[3]=='D' ?
      ml_horn_load_bank(ml_crate_bank_bytes,(uint32_t)bytes,&bank):0;
  bank_attempted=1;
  ml_crate_bank_ready=result==1;
  HF_API(mod)->log(mod,"EXOLAB CRATE AUDIO: bank result=%d id=%u bytes=%d",result,bank,bytes);
 }
 return ml_crate_bank_ready;
}

void exolab_crate_audio_tick(HfMod* mod,uint32_t unit,float dt)
{
 static uint32_t active_unit,voice,emitter=UINT32_MAX;
 static float remaining,radius_delay;
 static int failed;
 const uint32_t event=hf_wwise_id(ML_CRATE_RELOAD_EVENT);
 if(active_unit && active_unit!=unit){
  if(voice && ml_horn_stop_playing)ml_horn_stop_playing(voice,40,4);
  else if(voice && ml_horn_event_action && emitter!=UINT32_MAX)
   ml_horn_event_action(event,0,emitter,40,4,0);
  active_unit=0;voice=0;remaining=0.f;radius_delay=0.f;emitter=UINT32_MAX;failed=0;
 }
 if(!unit || !ml_crate_prepare_bank(mod,dt) || (!ml_horn_stop_playing && !ml_horn_event_action))return;
 active_unit=unit;
 if(radius_delay>0.f && (radius_delay-=dt)<=0.f && ml_horn_max_radius)
  HF_API(mod)->log(mod,"EXOLAB CRATE AUDIO: emitter=%u max_radius=%.1f m.",emitter,(double)ml_horn_max_radius(emitter));
 if(failed || (remaining-=dt)>0.f)return;
 voice=ml_audio_post(mod,unit,event,ML_HORN_ROOT,0,&emitter);
 remaining=ML_CRATE_RELOAD_SECONDS;
 if(!voice){
  failed=1;
  HF_API(mod)->log(mod,"EXOLAB CRATE AUDIO: crate unit %u has no usable Wwise emitter.",unit);
 }else{
  radius_delay=.15f;
  HF_API(mod)->log(mod,"EXOLAB CRATE AUDIO: playback accepted unit=%u emitter=%u voice=%u.",unit,emitter,voice);
 }
}

/* Post the confirmation on the EXO so the voice survives crate removal. */
void exolab_crate_audio_complete(HfMod* mod,uint32_t mech_unit)
{
 if(!ml_crate_prepare_bank(mod,0.f))return;
 const uint32_t event=hf_wwise_id(ML_CRATE_COMPLETE_EVENT);
 uint32_t emitter=UINT32_MAX;
 const uint32_t voice=ml_audio_post(mod,mech_unit,event,ML_HORN_ROOT,0,&emitter);
 if(voice){
  ml_completion_emitter=emitter;
  ml_completion_radius_wait=.15f;
 }
 HF_API(mod)->log(mod,"EXOLAB CRATE AUDIO: completion mech unit=%u emitter=%u voice=%u.",mech_unit,emitter,voice);
}
#endif





