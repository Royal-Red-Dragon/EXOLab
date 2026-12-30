/* Mech Lab 0.9.0: Super Destroyer menu + add-on catalog + profiles and
   additive shared mech systems ABI. SDK 17 native, no CRT required.
   This build deliberately does NOT alter the live Scout's native controller. */
#include "sdk/hellforge_mod.h"
#include "ml_reactor_rules.h"
#include "../live_entity.h"
#include "ml_hud_palette.h"
#include "ml_hud_activity.h"
#include "ml_assault_mobility.h"
#include "ml_assault_chin.h"
static int g_active_profile=-1; /* profile catalog reads the selected index */
static uint32_t g_deployment_frame=1u; /* Scout=1, Soldier=2, Assault=3 */
#include "ml_catalog.h"
#include "ml_smoke_utility.h"
#include <stddef.h>
#include <stdint.h>
static HfMod *g_mod;
static void ml_external_stats_dirty(void);
#include "ml_arsenal.h"
/* HellForge maps by vanilla page slot. Never link a field to a donor entity. */
unsigned exolab_editor_arms(unsigned page,HfEditorEntity *out){
 const char *pairs[][2]={{ML_W_PATRIOT_ROCKET_L,ML_W_PATRIOT_GATLING_R},
  {ML_W_PATRIOT_ROCKET_R,ML_W_PATRIOT_GATLING_L},
  {ML_W_BREAKTHROUGH_SHIELD_L,ML_W_BREAKTHROUGH_FLAK_R},
  {ML_W_EMANCIPATOR_AC_L,ML_W_EMANCIPATOR_AC_R}};
 unsigned n=0;
 if(page<4)for(unsigned i=0;i<2;i++){
  const MlArsenalDef *a=ml_arsenal_find(pairs[page][i]);
  if(a && a->entity && a->entity!=a->base)out[n++]=(HfEditorEntity){a->entity,a->base};
 }
 return n;
}
#include "ml_gladius_rotor.h"
#include "ml_turret_runtime.h"
#include "ml_coop.h"
#include "ml_climate_mission.h"
#include "ml_external_support.h"
#define ML_COOP_PROJECTILE_FX_IMPLEMENTATION
#include "ml_coop_projectile_fx.h"
#include "ml_provenance.h"
#include "ml_preview.h"

int _fltused=0;
static int g_menu_id,g_hud_id,g_hud_shown;
static volatile uint32_t g_state=HF_STATE_NONE,g_menu_open,g_menu_deploy_close,g_menu_confirm_close;
static uint32_t g_native_menu_presenter,g_menu_input_handoff;
static int g_loaded,g_frame_index,g_slot_index,g_equipment_scroll;
static int g_edit_name,g_loadout_modal,g_profile_scroll,g_modal_selected=-1;
static char g_modal_name[64];
static float g_stats_scroll;
static int g_stats_focus_arm=-1;
static MlProfile g_work;
static char g_feedback[160]="EXOLAB 0.14.252";
static uint32_t g_hud_aim_unit;
static uint32_t g_hud_unit,g_hud_heat,g_hud_fuel,g_hud_flags,g_hud_meters_available;
static int32_t g_hud_chin_ammo,g_hud_meltdown;
/* Support Utility is a game-thread-only action. The draw callback reads
 * bounded, published HUD values, never live Stingray pointers. */
static MlSmokeUtility g_smoke;
static uint32_t g_seer_count,g_seer_marks[10];
static uint32_t g_support_display,g_support_charges,g_support_maximum,g_support_cooldown;
static uint32_t g_smoke_display,g_smoke_charges,g_smoke_maximum,g_smoke_cd_seconds,g_smoke_active;
static uint32_t g_support_runtime_state;
static uint32_t g_smoke_last_selected_unit,g_smoke_last_selected_equipped;
/* Bridge to old-Bingus launcher Lua: updated only by the native game thread.
 * 0 = unavailable / unselected, 1 = locally piloting an EXOLab chassis whose
 * saved Support Utility is EXO Stratagem Launcher. Never depend on F6 draft. */
static uint32_t g_stratagem_utility_enabled;
ML_EXPORT uint32_t exolab_stratagem_utility_enabled(void){
 return __atomic_load_n(&g_stratagem_utility_enabled,__ATOMIC_ACQUIRE);
}
/* Saved equipment is queryable before boarding, so the companion can
 * prepare stock vehicle permission and render physical hardware at spawn.
 * Runtime input permission above is still exclusively PILOT-OWNED. */
static uint32_t g_stratagem_profile_equipped;
static uint32_t g_stratagem_profile_frame;
ML_EXPORT uint32_t exolab_stratagem_utility_profile_enabled(void){
 return __atomic_load_n(&g_stratagem_profile_equipped,__ATOMIC_ACQUIRE);
}
ML_EXPORT uint32_t exolab_stratagem_utility_profile_frame(void){
 return __atomic_load_n(&g_stratagem_profile_frame,__ATOMIC_ACQUIRE);
}

typedef short (__stdcall *MlSmokeKeyQuery)(int);
static MlSmokeKeyQuery g_smoke_key_query;
int exolab_pad_key(unsigned);
static HfFn_UnitFromHandle g_smoke_unit_lookup;
static HfFn_UnitNodeWorldPosition g_smoke_world_position;

static HfColour C_BG,C_PANEL,C_BORDER,C_ACCENT,C_GOLD,C_TEXT,C_DIM,C_SELECT;

/* Colours and interaction state are render-thread-owned unless explicitly atomic. */
static uint32_t g_sfx_pending;
static float g_sfx_hover_cooldown;
static char g_sfx_root[ML_PATH];
static int g_sfx_ready, g_sfx_failed;
#define EXOLAB_LOGO_W 288
#define EXOLAB_LOGO_H 110
#define EXOLAB_LOGO_BYTES (EXOLAB_LOGO_W*EXOLAB_LOGO_H*4)
static char g_logo_path[ML_PATH];
static char g_outline_path[ML_PATH];
static uint8_t g_logo_rgba[EXOLAB_LOGO_BYTES];
static int g_logo_loaded;
static HfImage*g_logo_image;
#define EXO_OUTLINE_W 256
#define EXO_OUTLINE_H 256
#define EXO_OUTLINE_BYTES (EXO_OUTLINE_W*EXO_OUTLINE_H*4)
static uint8_t g_outline_rgba[EXO_OUTLINE_BYTES];
static HfImage*g_outline_image;
static int g_outline_loaded;
static uint32_t g_sound_open_idx,g_sound_exit_idx,g_sound_confirm_idx;
static int g_button_index,g_hover_this,g_hover_previous;
static int g_delete_confirm;
static float g_delete_countdown;
static int g_stats_tab=1; /* 1 frame systems, 2 both weapon systems */
/* Render-owned hover state. Text receives no external edits from this path. */
typedef struct MlHoverCard {
 int valid, key, preview_index, external;
 char title[128], body[ML_EQUIPMENT_DESCRIPTION_BYTES], category[40];
} MlHoverCard;
static MlHoverCard g_hover_candidate;
static int g_hover_key=-1;
static float g_hover_time, g_ui_time, g_frame_dt;
static const HfInput *g_ui_input;
static uint32_t g_scan_requested; /* menu thread -> game-thread cache refresh */
/* Registration callbacks arrive on the HellForge game thread. Request that
 * the overlay snapshot be rebuilt on its next safe ship-side scan. */
static void ml_external_stats_dirty(void){
 __atomic_store_n(&g_scan_requested,1u,__ATOMIC_RELEASE);
}
#define ML_NATIVE_RUNTIME_PROFILE ml_running_profile
#include "ml_tuning.h"
#include "ml_native_passives.h"
#include "ml_tune_sync.h"
static float ml_guillotine_damage_factor(uint32_t weapon,uint32_t kind);
#include "ml_passive_live.h"
#include "ml_stats.h"
#include "ml_weapon_preview.h"
#include "ml_guidance_preview.h"
static int g_stat_lease=-1;
static void ui_hover_offer(int key,const char*name,const char*body,const char*category,int preview,int external);
static void ui_hover_draw(const HfDraw*d,const HfInput*in);
static void ui_external_marker(const HfDraw*d,float x,float y,const char*key);
static void ui_focus_slot(int slot);
static void ui_txt(const HfDraw*,float,float,const char*,float,HfColour);

/* Stable, read-only reactor equipment lookup. Game-thread only. */
static int ml_reactor_resolve(const char*id,MlReactorValues*out){
 if(!out||out->size<sizeof(MlReactorValues))return 0;
 if(!id||!id[0]||ml_equal(id,"somethinglurks.reactor.standard")){
  *out=ml_reactor_standard();return 1;
 }
 for(int i=0;i<g_equip_count;i++)
  if(ml_equal(g_equip[i].id,id)&&ml_equal(g_equip[i].kind,"reactor")){
   *out=ml_reactor_resources(g_equip[i].reactor,ml_reactor_rule(id));return 1;
  }
 return 0;
}
static const MlReactorApi g_reactor_api={sizeof(MlReactorApi),ML_REACTOR_ABI,ml_reactor_resolve};
ML_EXPORT const MlReactorApi*mechlab_get_reactor_api(uint32_t requested_abi){
 return requested_abi==ML_REACTOR_ABI?&g_reactor_api:0;
}
#define ML_SFX_HIGHLIGHT 1u
#define ML_SFX_SELECT 2u
#define ML_SFX_CONFIRM 3u
#define ML_SFX_DENY 4u
#define ML_SFX_OPEN 5u
#define ML_SFX_EXIT 6u
#define ML_SOUND_ASYNC 0x0001u
#define ML_SOUND_NODEFAULT 0x0002u
#define ML_SOUND_FILENAME 0x00020000u

typedef int (__stdcall *MlPlaySoundA)(const char *,void *,unsigned int);
static MlPlaySoundA g_play_sound;
static void ml_sound_request(uint32_t s){
 /* A render callback never calls Win32 audio functions: it only submits a
    bounded event for the next game-thread tick. Confirmation wins over hover. */
 if(s){
  uint32_t prev=__atomic_load_n(&g_sfx_pending,__ATOMIC_ACQUIRE);
  while(prev<s && !__atomic_compare_exchange_n(&g_sfx_pending,&prev,s,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){}
 }
}
#include "ml_warhorn.h"
static void ml_sound_init(HfMod*mod){
 const HfApi*a=HF_API(mod);
 for(uint32_t i=0;i<512;i++){
  HfModInfo info={0};info.size=sizeof info;
  if(!a->mods(mod,i,&info))break;
  if(info.id&&info.folder&&ml_equal(info.id,"somethinglurks.mech-lab")){
   ml_copy(g_logo_path,sizeof g_logo_path,info.folder);
   int l=ml_str_len(g_logo_path);
   if(l && g_logo_path[l-1]!='\\' && g_logo_path[l-1]!='/')ml_cat(g_logo_path,sizeof g_logo_path,"\\");
   ml_cat(g_logo_path,sizeof g_logo_path,"images\\exolab_logo.rgba");
   ml_copy(g_outline_path,sizeof g_outline_path,info.folder);
   int outline_n=ml_str_len(g_outline_path);
   if(outline_n&&g_outline_path[outline_n-1]!='\\'&&g_outline_path[outline_n-1]!='/')ml_cat(g_outline_path,sizeof g_outline_path,"\\");
   ml_cat(g_outline_path,sizeof g_outline_path,"images\\exo_outline.rgba");
   ml_copy(g_sfx_root,sizeof g_sfx_root,info.folder);
   int n=ml_str_len(g_sfx_root);
   if(n&&g_sfx_root[n-1]!='\\'&&g_sfx_root[n-1]!='/')ml_cat(g_sfx_root,sizeof g_sfx_root,"\\");
   ml_cat(g_sfx_root,sizeof g_sfx_root,"sfx\\");break;
  }
 }
 void* module=LoadLibraryA("winmm.dll");
 if(module)g_play_sound=(MlPlaySoundA)(void*)GetProcAddress(module,"PlaySoundA");
 g_sfx_ready=(g_play_sound&&g_sfx_root[0])?1:0;
 a->log(mod,"EXOLAB SFX: media=%s engine=winmm/PlaySoundA status=%s",g_sfx_root[0]?"LOCAL WAV":"NOT FOUND",g_sfx_ready?"READY":"DISABLED");
}
static void ml_logo_load(HfMod*mod){
 if(!g_logo_path[0])return;
 void*file=CreateFileA(g_logo_path,ML_FILE_READ,ML_FILE_SHARE_READ,0,ML_OPEN_EXISTING,ML_FILE_NORMAL,0);
 if(file==ML_INVALID_HANDLE){HF_API(mod)->log(mod,"EXOLAB LOGO: file unavailable");return;}
 unsigned long got=0;int ok=ReadFile(file,g_logo_rgba,EXOLAB_LOGO_BYTES,&got,0);
 CloseHandle(file);
 g_logo_loaded=ok && got==EXOLAB_LOGO_BYTES;
 HF_API(mod)->log(mod,"EXOLAB LOGO: loaded=%d pixels=%lu",g_logo_loaded,got);
}
static void ml_outline_load(HfMod*mod){
 if(!g_outline_path[0])return;
 void*f=CreateFileA(g_outline_path,ML_FILE_READ,ML_FILE_SHARE_READ,0,ML_OPEN_EXISTING,ML_FILE_NORMAL,0);
 if(f==ML_INVALID_HANDLE){HF_API(mod)->log(mod,"EXOLAB SCHEMATIC: outline RGBA unavailable");return;}
 unsigned long got=0;int ok=ReadFile(f,g_outline_rgba,EXO_OUTLINE_BYTES,&got,0);
 CloseHandle(f);
 g_outline_loaded=ok&&got==EXO_OUTLINE_BYTES;
 HF_API(mod)->log(mod,"EXOLAB SCHEMATIC: custom outline loaded=%d bytes=%lu",g_outline_loaded,got);
}
static void ui_outline_draw(const HfDraw*d,float x,float y,float size){
 if(g_outline_loaded&&d->image_create&&d->image){
  if(!g_outline_image)g_outline_image=d->image_create(EXO_OUTLINE_W,EXO_OUTLINE_H,g_outline_rgba);
  if(g_outline_image){HfRect r={x,y,x+size,y+size};d->image(g_outline_image,&r,0,HF_RGBA(255,255,255,255));return;}
 }
 ui_txt(d,x+size*.18f,y+size*.5f,"EXO OUTLINE UNAVAILABLE",12,C_DIM);
}
static void ui_logo_draw(const HfDraw*d,float x,float y,float w,float h){
 if(g_logo_loaded&&d->image_create&&d->image){
  if(!g_logo_image)g_logo_image=d->image_create(EXOLAB_LOGO_W,EXOLAB_LOGO_H,g_logo_rgba);
  if(g_logo_image){HfRect r={x,y,x+w,y+h};d->image(g_logo_image,&r,0,HF_RGBA(255,255,255,255));return;}
 }
 /* If the current overlay does not support image_create, leave an identifiable label. */
 ui_txt(d,x+8,y+45,"EXOLab",30,C_TEXT);
}
static void ml_sound_tick(HfMod*mod,float dt){
 if(g_sfx_hover_cooldown>0.f)g_sfx_hover_cooldown-=dt;
 uint32_t which=__atomic_exchange_n(&g_sfx_pending,0u,__ATOMIC_ACQ_REL);
 if(!which||!g_sfx_ready)return;
 if(which==ML_SFX_HIGHLIGHT){
  if(g_sfx_hover_cooldown>0.f)return;
  g_sfx_hover_cooldown=.10f;
 }
 const char*name="highlight.wav";
 if(which==ML_SFX_OPEN){name=(g_sound_open_idx++&1)?"open_1.wav":"open_0.wav";}
 else if(which==ML_SFX_EXIT){name=(g_sound_exit_idx++&1)?"exit_1.wav":"exit_0.wav";}
 else if(which==ML_SFX_CONFIRM){
  uint32_t v=g_sound_confirm_idx++%3;name=v==0?"confirm_0.wav":v==1?"confirm_1.wav":"confirm_2.wav";
 }else if(which==ML_SFX_DENY)name="deny.wav";
 else if(which==ML_SFX_SELECT)name="select.wav";
 char path[ML_PATH];ml_copy(path,sizeof path,g_sfx_root);ml_cat(path,sizeof path,name);
 if(!g_play_sound(path,0,ML_SOUND_FILENAME|ML_SOUND_ASYNC|ML_SOUND_NODEFAULT)&&!g_sfx_failed){
  g_sfx_failed=1;HF_API(mod)->log(mod,"EXOLAB SFX: cannot play local WAV %s (audio will remain optional)",path);
 }
}
#include "ml_bindings.h"
#include "../frames/sprint_ramp.h"
#include "ml_registration_details.h"
#include "ml_settings.h"
#include "ml_menu.h"

int exolab_menu_is_open(void){
 return __atomic_load_n(&g_menu_open,__ATOMIC_ACQUIRE)!=0;
}

int exolab_open_menu(HfMod *mod){
 if(!g_menu_id || exolab_menu_is_open())return 0;
 if(!ml_menu_can_open(NULL)){
  const uint32_t presenter=__atomic_load_n(&g_native_menu_presenter,__ATOMIC_ACQUIRE);
  if(presenter)HF_API(mod)->log(mod,"EXOLAB MENU: native presenter %u has input; open skipped",presenter);
  return 0;
 }
 HF_API(mod)->screen_show(mod,g_menu_id,1);
 return 1;
}

#include "ml_game_hud.h"
enum MlEnergyHudState {ML_ENERGY_READY,ML_ENERGY_CHARGING,ML_ENERGY_FIRING,ML_ENERGY_COOLING};
static unsigned ml_expansion_hud_status(uint32_t weapon);
static uint32_t ml_guillotine_status(uint32_t weapon);
#include "ml_combat_hud_data.h"
#include "ml_pilot_sfx.h"
#include "ml_reticle_art.h"
#include "ml_arm_reticle.h"
#include "ml_amc_sight.h"
#include "ml_combat_hud_draw.h"
typedef struct MwLine {uint32_t hp,max,name,slot,zone;} MwLine;
const char *exolab_wrench_name(uint32_t name){
 for(unsigned i=0;i<sizeof ml_combat_zone_names/sizeof *ml_combat_zone_names;i++)
  if(name==ml_combat_zone_names[i].hash)return ml_combat_zone_names[i].name;
 return NULL;
}
unsigned exolab_wrench_zones(HfMod *mod,uint32_t id,unsigned slot,MwLine *out){
 MlCombatOwner owner={0};
 const void *entry=ml_combat_owner(mod,id,&owner);
 if(!entry)return 0;
 MlCombatHud sample={0};
 MlHudHp hp=ml_combat_health(mod,hf_global_HealthManager(mod),entry,owner,&sample,10+slot);
 unsigned n=0;
 if(hp.maximum)out[n++]=(MwLine){hp.current,hp.maximum,0,slot,0};
 for(unsigned i=0;i<sample.count && i<ML_HUD_ZONES;i++){
  MlHudRegion *r=&sample.regions[i];
  if(r->hp.maximum)out[n++]=(MwLine){r->hp.current,r->hp.maximum,r->name,slot,r->index+1};
 }
 return n;
}
#include "ml_hud.h"
#include "ml_mouse_handoff.h"

static void ml_stats_entities_ready(HfMod *mod,HfEvent event,void*user){
 (void)mod;(void)event;(void)user;ml_external_stats_dirty();
}
#include "ml_stratagem_launcher.h"
#include "ml_equipment_visuals.h"
static void ml_utility_actions_load(HfMod *mod);
static void ml_game_loaded(HfMod*mod,HfEvent event,void*user){
 (void)event;(void)user;
 ml_scan_addons(mod);ml_profile_load(mod);ml_pref_load();tune_load();
 if(g_frame_count){g_frame_index=0;g_slot_index=0;
  ml_copy(g_work.name,sizeof g_work.name,"NEW CONFIGURATION");
  ml_copy(g_work.frame_id,sizeof g_work.frame_id,g_frames[0].id);
  if(g_profile_count && !ui_profile_load(g_active_profile>=0&&g_active_profile<g_profile_count?g_active_profile:0)){
   g_active_profile=-1;
   for(int i=0;i<g_profile_count;i++)
    if(!ml_frame_paused(g_profiles[i].frame_id) && ui_profile_load(i))break;
  }
 }
 ml_external_catalog_ready=1;
 ml_external_stats_dirty();
 ml_preview_load(mod);
 ml_sound_init(mod);
 ml_pilot_sfx_init(mod);
 ml_logo_load(mod);
 ml_outline_load(mod);
 ml_combat_load_images(mod);
 rt_load(mod);
 ml_optics_overlay_load(mod);
 g_smoke_unit_lookup=hf_fn_UnitFromHandle(mod);
 g_smoke_world_position=hf_fn_UnitNodeWorldPosition(mod);
  void*user32=LoadLibraryA("user32.dll");
 if(user32)g_smoke_key_query=(MlSmokeKeyQuery)GetProcAddress(user32,"GetAsyncKeyState");
 pad_init();
 ml_warhorn_init(mod,user32);
 ml_mouse_init(user32);
 HF_API(mod)->log(mod,"EXOLAB SMOKE: utility_input=%u unit_lookup=%u node_world_position=%u facing=weapon_mount_nodes_84_83_calibrated_CW150 explosion_action=%u (G3 type=%u)",
  g_smoke_key_query!=0,g_smoke_unit_lookup!=0,g_smoke_world_position!=0,
  HF_API(mod)->spawn_explosion!=0,HF_EXPLOSION_G3_SMOKE_DETONATION);
 ml_game_hud_bind(mod);
 ml_passive_live_init(mod);
 ml_utility_actions_load(mod);
 ml_launcher_init(mod);
 ml_equipment_visual_init(mod);
 ml_flak_reload_init(user32);
 g_loaded=1;
}
static void ml_utility_actions_reset(void);
static void ml_smoke_sessions_reset(void);
static void ml_prometheus_reset(void);
static void ml_mission_end(HfMod*mod,const HfStateEvent*event,void*user){
 (void)event;(void)user;ml_runtime_reset();
 ml_stock_ammo_tick(mod,0);
 ml_warhorn_mission_end(mod);
 ml_pilot_sfx_reset();
 ml_smoke_reset(&g_smoke);
 ml_smoke_sessions_reset();
 ml_utility_actions_reset();
 ml_launcher_reset();
 ml_equipment_visual_reset(mod);
 ml_doghouse_reset();
 ml_flak_reload_reset();
 ml_coop_pilot(mod,0,0);
 ml_coop_reset();
 ml_prometheus_reset();
 ml_combat_kill_reset();
 ml_spare_reset();
 ml_turret_runtime_reset();
 ml_passive_live_reset();
 __atomic_store_n(&g_hud_chin_ammo,0,__ATOMIC_RELEASE);
 __atomic_store_n(&g_smoke_display,0u,__ATOMIC_RELEASE);
 __atomic_store_n(&g_stratagem_utility_enabled,0u,__ATOMIC_RELEASE);
 __atomic_store_n(&g_stratagem_profile_equipped,0u,__ATOMIC_RELEASE);
 __atomic_store_n(&g_stratagem_profile_frame,0u,__ATOMIC_RELEASE);
}
/* Only the activated saved profile qualifies: editing the F6 draft does not
 * grant a utility that was never saved and deployed. */
#include "ml_utilities.h"
#include "ml_utility_actions.h"
#include "ml_guillotine_runtime.h"
#include "ml_crew_animation.h"
#include "ml_expansion_runtime.h"
#include "ml_plasma_recharge.h"
#include "ml_reticle_motion.h"
#include "ml_tesla_pose_trace.h"

int exolab_camera_wheel(void*,int);
void exolab_camera_tick(HfMod*,uint32_t,unsigned,int,int,int,uint32_t,float);

void exolab_scout_warm_donors(HfMod *mod);
void exolab_assault_warm_donors(HfMod *mod);
void exolab_drumbeat_warm_donors(HfMod *mod);
void exolab_ballista_warm_donors(HfMod *mod);

static int ml_profile_get_item(const MlProfile *,const char *,char *,uint32_t);

static void ml_game_tick(HfMod*mod,float dt,void*user){
 (void)user;
 const HfApi*a=HF_API(mod);
 uint32_t state=a->game_state(mod);
 __atomic_store_n(&g_state,state,__ATOMIC_RELEASE);
 ml_bolt_tick(mod,dt);
 if(ml_effect_donors_pending){
  ml_effect_donors_tick(mod,state);
  if(!ml_effect_donors_pending){
   exolab_scout_warm_donors(mod);
   exolab_assault_warm_donors(mod);
   exolab_drumbeat_warm_donors(mod);
   exolab_ballista_warm_donors(mod);
  }
 }
 ml_coop_tick(mod,state,dt);
 ml_piledriver_coop_tick(mod,state,dt);
 ml_piledriver_flash_tick(mod,state,dt);
 ml_climate_tick(mod,state,dt);
 ml_bundled_registration_tick(mod,state,dt);
 ml_registration_table_tick(mod,state,dt);
 exolab_frame_deck_tick();
 ml_game_hud_tick(mod,state,dt);
 /* The Loadout presenter can be open while the game still reports SHIP. */
 HfMenuStates *ui=hf_global_MenuStates(mod);
 uint32_t presenter=0,depth=0;
 const int smoke_menu_blocked=ui &&
     a->read((uintptr_t)&ui->presenter,&presenter,sizeof presenter)==0 &&
     a->read((uintptr_t)&ui->depth,&depth,sizeof depth)==0 &&
     presenter && presenter<=10000u && depth<=5u;
 __atomic_store_n(&g_native_menu_presenter,smoke_menu_blocked?presenter:0u,__ATOMIC_RELEASE);
 ml_bindings_tick(mod,dt);
 static int menu_key_was_down;
 const int menu_key_down=exolab_binding_down(ML_BIND_MENU);
 const int menu_key_pressed=menu_key_down && !menu_key_was_down;
 if(menu_key_pressed && !smoke_menu_blocked && state==HF_STATE_SHIP){
  if(exolab_menu_is_open())a->screen_show(mod,g_menu_id,0);
  else exolab_open_menu(mod);
 }
 menu_key_was_down=menu_key_down;
 const uint32_t deploy_close=__atomic_exchange_n(&g_menu_deploy_close,0u,__ATOMIC_ACQ_REL);
 if(g_menu_id && (deploy_close || ((state!=HF_STATE_SHIP || smoke_menu_blocked) && exolab_menu_is_open())))
  a->screen_show(mod,g_menu_id,0);
 ml_native_input_handoff(mod,state,smoke_menu_blocked?presenter:0u,menu_key_pressed,dt);
 ml_runtime_tick(dt);
 if(state==HF_STATE_MISSION || state==HF_STATE_SHIP)ml_runtime_meltdowns(ml_meltdown,mod);
 if(state==HF_STATE_MISSION)ml_prometheus_tick(mod,dt);
 if(state==HF_STATE_MISSION)ml_coop_effect_tick(mod);
 ml_sound_tick(mod,dt);
 if(state==HF_STATE_SHIP && __atomic_load_n(&ml_stats_ready,__ATOMIC_ACQUIRE))ml_native_apply(mod);
 if((state==HF_STATE_SHIP || state==HF_STATE_PREPARE_MISSION || state==HF_STATE_MISSION) &&
    __atomic_exchange_n(&g_scan_requested,0u,__ATOMIC_ACQ_REL)){
  if(!ml_stats_capture(mod))ml_external_stats_dirty();
 }
 MlSnapshot s={.size=sizeof s};ml_runtime_hud(&s);
 /* Dev Section's test yard runs in Ship. Require a live Assault pilot
  * snapshot there, just as the mission HUD requires an occupied exosuit. */
 int piloting=s.entity&&s.unit&&(state==HF_STATE_MISSION||
  (state==HF_STATE_SHIP&&(s.features&ML_FEATURE_RESERVES_HUD)));
 int utilities_blocked=smoke_menu_blocked||__atomic_load_n(&g_menu_open,__ATOMIC_ACQUIRE);
 static uint32_t pilot_unit;
 const int boarding=piloting && pilot_unit!=s.unit;
 pilot_unit=piloting?s.unit:0;
 if(boarding)a->log(mod,"EXOLAB BOARD: first pilot snapshot entity=%u unit=%u",s.entity,s.unit);
 ml_guillotine_tick(mod,&s,piloting,utilities_blocked,dt);
 ml_expansion_tick(mod,&s,piloting,utilities_blocked,dt);
 if(boarding)a->log(mod,"EXOLAB BOARD: arm update complete");
 ml_plasma_tick(mod,state,&s,piloting,dt);
 MlCombatOwner hud_pilot;
 unsigned camera_frame=piloting && ml_combat_owner(mod,s.entity,&hud_pilot) && hud_pilot.unit==s.unit?
  ml_coop_chassis_frame(hud_pilot.resource):0;
 ml_coop_pilot(mod,piloting?s.entity:0,piloting?s.unit:0);
 if(ML_ENABLE_TESLA)ml_tesla_pose_tick(mod,state,piloting?s.entity:0);
 precision_poll(mod);
 ml_passive_live_tick(mod,dt,piloting,&s);
 ml_spare_service_tick(mod,state,dt);
 ml_combat_sample(mod,&s,piloting,dt);
 if(boarding)a->log(mod,"EXOLAB BOARD: combat state sampled");
 ml_stock_ammo_tick(mod,camera_frame &&
                   (ml_coop_role!=HF_SESSION_JOINER || ml_combat_ammo_ready));
 ml_pilot_sfx_tick(&s,piloting);
 int32_t chin=piloting?exolab_assault_chin_ammo(mod,s.entity,s.unit):0;
 __atomic_store_n(&g_hud_chin_ammo,chin,__ATOMIC_RELEASE);
 float meltdown=piloting?ml_runtime_meltdown_remaining(s.entity,s.unit):-1.f;
 __atomic_store_n(&g_hud_meltdown,meltdown<0.f?0:(int32_t)(meltdown+.999f)+1,__ATOMIC_RELEASE);
 if(piloting&&s.max_heat>0.f){
  uint32_t hp=(uint32_t)(s.heat/s.max_heat*1000.f+0.5f);
  uint32_t fp=s.max_fuel>0.f?(uint32_t)(s.fuel/s.max_fuel*1000.f+0.5f):0u;
  __atomic_store_n(&g_hud_meters_available,ML_HUD_HEAT|(s.max_fuel>0.f?ML_HUD_FUEL:0),__ATOMIC_RELEASE);
  __atomic_store_n(&g_hud_heat,hp,__ATOMIC_RELEASE);
  __atomic_store_n(&g_hud_fuel,fp,__ATOMIC_RELEASE);
  __atomic_store_n(&g_hud_flags,s.flags,__ATOMIC_RELEASE);
 }else{
  __atomic_store_n(&g_hud_meters_available,0u,__ATOMIC_RELEASE);
  __atomic_store_n(&g_hud_flags,0u,__ATOMIC_RELEASE);
 }
 int show=piloting || state==HF_STATE_MISSION;
 __atomic_store_n(&g_hud_unit,piloting?s.unit:0,__ATOMIC_RELEASE);
 if(smoke_menu_blocked)show=0;
 ml_mouse_tick(mod,state,utilities_blocked,dt);

 const MlProfile *launcher_profile=piloting?
    ml_coop_chassis_profile(ml_coop_last_pilot.resource):ml_running_profile();
 const uint32_t stratagem_frame=ml_stratagem_selected(launcher_profile)?
    ml_coop_frame(launcher_profile->frame_id):0;
 const uint32_t stratagem_loadout=state==HF_STATE_MISSION && stratagem_frame!=0;
 const uint64_t launcher_chassis=!stratagem_frame?0:piloting?ml_coop_last_pilot.resource:
    exolab_player_chassis(stratagem_frame,exolab_local_deploy_slot());
 const uint32_t launcher_mount=piloting && launcher_chassis &&
    ml_coop_last_pilot.resource==launcher_chassis?ml_coop_last_pilot.entity:0;
 ml_launcher_tick(mod,state,ml_horn_avatar,launcher_chassis,launcher_mount,smoke_menu_blocked,dt);
 if(state==HF_STATE_MISSION){
  char auxiliary[96]={0};
  ml_profile_get_item(launcher_profile,"utility.2",auxiliary,sizeof auxiliary);
  ml_doghouse_tick(mod,dt,piloting?s.entity:0,ml_equal(auxiliary,ML_U_DOGHOUSE));
  ml_equipment_visual_tick(mod,dt,piloting?s.entity:0,piloting?s.unit:0);
 }
 __atomic_store_n(&g_stratagem_profile_frame,stratagem_frame,__ATOMIC_RELEASE);
 __atomic_store_n(&g_stratagem_profile_equipped,stratagem_loadout,__ATOMIC_RELEASE);
 __atomic_store_n(&g_stratagem_utility_enabled,
    (uint32_t)(stratagem_loadout&&launcher_mount),__ATOMIC_RELEASE);
 void *camera_window=camera_frame?ml_mouse_game_window():NULL;
 int camera_blocked=utilities_blocked || ml_health_map_open() || !camera_window;
 const int aiming=camera_frame && !camera_blocked && !exolab_game_hud_hidden();
 __atomic_store_n(&g_hud_aim_unit,aiming?s.unit:0,__ATOMIC_RELEASE);
 uint32_t camera_arms[5]={0};
 if(camera_frame && !camera_blocked)ml_turret_mount_children(mod,s.entity,camera_arms);
 const uint32_t scope=ml_amc_scope_tick(mod,piloting?s.entity:0,s.unit,!camera_frame || camera_blocked,camera_arms,dt);
 int wheel=exolab_camera_wheel(camera_window,camera_frame && !camera_blocked)+(camera_frame && !camera_blocked?pad_zoom:0);
 exolab_camera_tick(mod,camera_frame?s.unit:0,camera_frame,camera_blocked,
                    exolab_binding_down(ML_BIND_OPTICS),wheel,scope,dt);
 ml_amc_camera_audio(mod,camera_frame?s.unit:0,scope,dt);
 amc_sight_update(mod,s.unit,scope,camera_arms);
 ml_arm_reticle_tick(mod,&s,aiming || (scope && !camera_blocked),dt);
 if(boarding)a->log(mod,"EXOLAB BOARD: camera and aim updated");
 ml_flak_reload_tick(mod,piloting?s.entity:0,utilities_blocked,dt);
 ml_utility_actions_tick(mod,piloting,utilities_blocked,dt,&s);
 if(state==HF_STATE_MISSION && ml_coop_role==HF_SESSION_JOINER)
  ml_external_support_observe(piloting?s.entity:0);
 ml_external_support_tick(state==HF_STATE_MISSION && piloting?s.entity:0,
    !utilities_blocked && !ml_health_map_open() && exolab_binding_down(ML_BIND_SUPPORT),dt);
 if(state==HF_STATE_MISSION && exolab_frv_chin_resource()){
  ml_frv_chin_observe();
  exolab_frv_chin_pilot(camera_frame==EXOLAB_ASSAULT_FRAME?s.entity:0,
      !camera_blocked && exolab_binding_down(ML_BIND_TERTIARY),dt);
 }
 ml_smoke_tick(mod,dt,piloting,&s,utilities_blocked);
 if(state==HF_STATE_MISSION)ml_coop_utility_host_tick(mod,dt);
 ml_utility_sync_tick(mod,state,piloting,&s,dt);
 uint32_t horn_unit=(state==HF_STATE_MISSION||state==HF_STATE_SHIP)&&s.entity?s.unit:0;
 ml_warhorn_tick(mod,horn_unit,utilities_blocked,exolab_binding_down(ML_BIND_HORN),dt);
 if(state==HF_STATE_MISSION){
  MlCrewPose pose={0};
  exolab_chin_crew_pose(horn_unit,&pose);
  if(horn_unit && ml_horn_unit==horn_unit && ml_horn_voice)pose.flags|=ML_CREW_HORN;
  ml_crew_animation_pose(piloting?s.unit:0,&pose);
  ml_coop_crew_send(mod,pose,dt);
  ml_crew_animation_tick(mod,piloting?s.unit:0,dt);
  ml_warhorn_remote_tick(mod,horn_unit,dt);
 }
 if(state==HF_STATE_MISSION||state==HF_STATE_SHIP){
  const int turret_expected[2]={ml_turret_selected(0),ml_turret_selected(1)};
  ml_turret_runtime_tick(mod,piloting?s.entity:0,turret_expected,dt);
 }
 if(piloting &&
    (__atomic_load_n(&ml_external_support_status,__ATOMIC_ACQUIRE) || __atomic_load_n(&g_seer_count,__ATOMIC_ACQUIRE) || __atomic_load_n(&g_support_display,__ATOMIC_ACQUIRE) || __atomic_load_n(&g_smoke_display,__ATOMIC_ACQUIRE) ||
     (__atomic_load_n(&g_turret_status[0].show,__ATOMIC_ACQUIRE)||__atomic_load_n(&g_turret_status[1].show,__ATOMIC_ACQUIRE)) || chin) && !smoke_menu_blocked){
  show=1;
  __atomic_store_n(&g_hud_unit,s.unit,__ATOMIC_RELEASE);
 }
 if(show!=g_hud_shown&&g_hud_id){
  a->screen_show(mod,g_hud_id,show);g_hud_shown=show;

 }
 if(boarding)a->log(mod,"EXOLAB BOARD: first pilot update complete");
}
/* Reuse the existing event subscriptions from the working boarding build. */
static void ml_mounted_self_damage(HfMod *mod,HfDamagePreEvent *event,void *unused){
 hsg_damage_guard(mod,event,unused);
 ml_piledriver_self_damage(mod,event,unused);
}
ML_EXPORT int hellforge_mod_init(const HfApi *api,HfMod*mod){
 if(!api||!mod||api->version<17||api->size<offsetof(HfApi,screen_show)+sizeof(void*)||!api->add_screen||!api->mods||!api->game_state)return 1;
 g_mod=mod;ui_colors();
 /* All standard mounted weapons are registered as independent entities at
  * initialization, before the game builds its entity component catalog. */
 if(hf_hook_WeaponHeatRecord(mod,ml_guillotine_heat_record,&ml_guillotine_record_next,0))
  api->log(mod,"EXOLAB ENERGY: live charge gate unavailable");
 if(hf_hook_BeamWeaponUpdate(mod,ml_guillotine_beam_update,&ml_guillotine_update_next,0))
  api->log(mod,"EXOLAB GUILLOTINE: beam update hook unavailable");
 if(hf_hook_BeamTypeOf(mod,ml_guillotine_beam_type,&ml_guillotine_type_next,0))
  api->log(mod,"EXOLAB GUILLOTINE: beam type hook unavailable");
 if(hf_hook_WeaponHeatStep(mod,ml_guillotine_heat_step,&ml_guillotine_heat_next,0))
  api->log(mod,"EXOLAB ENERGY: native heat pulse hook unavailable");
 ml_expansion_runtime_init(mod);
 ml_arsenal_register(mod);
 ml_coop_effect_register(mod);
 gr8_register(mod);
 if(api->on(mod,HF_EVENT_PROJECTILES_READY,gr8_ready,NULL))return 1;
 ml_projectile_fx_register(mod);
 if(api->on(mod,HF_EVENT_PROJECTILES_READY,ml_coop_effect_rows_ready,NULL))return 1;
 if(api->on(mod,HF_EVENT_PROJECTILES_READY,ml_projectile_fx_ready,NULL))return 1;
 if(api->on(mod,HF_EVENT_PROJECTILES_READY,ml_new_arm_rows_ready,NULL))return 1;
 ml_turret_register(mod);
 if(api->on(mod,HF_EVENT_ENTITIES_READY,ml_arsenal_entities_ready,NULL))return 1;
 if(api->on(mod,HF_EVENT_ENTITIES_READY,ml_pacifier_audio_ready,NULL))return 1;
 if(api->on(mod,HF_EVENT_ENTITIES_READY,ml_turret_entities_ready,NULL))return 1;
 if(api->on(mod,HF_EVENT_ENTITIES_READY,ml_stats_entities_ready,NULL))return 1;
 if(api->on(mod,HF_EVENT_PROJECTILES_READY,ml_stats_entities_ready,NULL))return 1;
 HfScreen menu={0};menu.size=sizeof menu;menu.name="EXOLab - Super Destroyer";
 menu.flags=HF_SCREEN_MODAL;menu.draw=ml_menu_draw;
 menu.can_open=ml_menu_can_open;menu.opened=ml_menu_opened;
 g_menu_id=api->add_screen(mod,&menu);if(!g_menu_id)return 1;
 HfScreen hud={0};hud.size=sizeof hud;hud.name="EXOLab Runtime HUD";
 hud.key=0;hud.flags=0;hud.draw=ml_hud_draw;
 g_hud_id=api->add_screen(mod,&hud);
 if(hf_on_game_loaded(mod,ml_game_loaded,0))return 1;
 if(hf_on_game_thread(mod,ml_game_tick,0))return 1;
 if(hf_on_damage(mod,ml_piledriver_flash_damage,0,0))api->log(mod,"EXOLAB PILEDRIVER: damage effect listener unavailable");
 if(hf_on_damage_pre(mod,ml_mounted_self_damage,0,0))api->log(mod,"EXOLAB MOUNT: self-damage guard unavailable");
 if(hf_on_damage_pre(mod,ml_passive_damage,0,0))api->log(mod,"EXOLAB PASSIVE: damage listener unavailable");
 if(hf_on_mission_end(mod,ml_mission_end,0,0))return 1;
 if(hf_on_player_spawn(mod,ml_coop_player_avatar,NULL,0) || hf_on_player_down(mod,ml_coop_player_avatar,NULL,0))
  api->log(mod,"EXOLAB COOP: peer avatar events unavailable");
 if(hf_on_player_spawn(mod,ml_warhorn_player_spawn,NULL,0))return 1;
 if(hf_on_player_down(mod,ml_warhorn_player_down,NULL,0))return 1;
 hf_on_spawn(mod,ml_equipment_visual_spawn,0,0);
 hf_on_stratagem(mod,ml_doghouse_call,0,0);
 hf_on_stat(mod,ml_doghouse_stat,0,0);
 if(hf_on_spawn(mod,ml_prometheus_spawn,0,0) || hf_on_kill(mod,ml_prometheus_kill,0,0))
  api->log(mod,"EXOLAB PROMETHEUS: destruction event registration unavailable");
 hf_on_kill(mod,ml_pilot_sfx_kill,0,0);
 hf_on_kill(mod,ml_combat_kill,0,0);
 hf_on_explosion(mod,ml_prometheus_explosion_event,0,0);
 hf_on_explosion(mod,ml_utility_explosion_effect,0,0);
 hf_on_kill(mod,ml_equipment_visual_destroyed,0,0);
 if(hf_subscribe_(mod,HF_ON_MESSAGE,HF_LISTENER_(ml_coop_message),0,0))api->log(mod,"EXOLAB COOP: mod messages unavailable");
 if(api->size>=offsetof(HfApi,rpc_listen)+sizeof api->rpc_listen && api->rpc_listen){
  int enter=api->rpc_listen(mod,HF_RPC_REQUEST_ENTER_SEAT_COLLECTION,ml_coop_seat_rpc,NULL,0);
  int success=api->rpc_listen(mod,HF_RPC_REQUEST_SEAT_SUCCESS,ml_coop_seat_rpc,NULL,0);
  api->rpc_listen(mod,HF_RPC_ADD_PROJECTILE_TO_MANAGER,ml_projectile_fx_receive,NULL,0);
  if(ML_ENABLE_TESLA){
   api->rpc_listen(mod,HF_RPC_FIRE_SINGLE_ROUND,ml_tesla_trace_fire_rpc,NULL,0);
   api->rpc_listen(mod,HF_RPC_FIRE_SINGLE_ROUND_ADVANCED,ml_tesla_trace_fire_rpc,NULL,0);
   api->rpc_listen(mod,HF_RPC_FIRE_MOUNTED_WEAPON,ml_tesla_trace_fire_rpc,NULL,0);
  }
  api->log(mod,"EXOLAB COOP: native seat diagnostics enter=%d success=%d",enter,success);
 }
 if(hf_on_spawn(mod,ml_coop_spawn,0,0))api->log(mod,"EXOLAB COOP: spawn events unavailable");
 if(hf_on_kill(mod,ml_coop_destroyed,0,0))api->log(mod,"EXOLAB COOP: kill events unavailable");
 if(hf_on_spawn(mod,ml_turret_spawn,0,0))api->log(mod,"EXOLAB AUTOTURRET: chassis spawn listener unavailable");
 return 0;
}

/* Active saved loadout is a game-thread-only read-only bridge for frame adapters.
   Never expose editable profile buffers or internal arrays across DLLs. */
static int ml_profile_get_item(const MlProfile *p,const char *slot_id,char *out,uint32_t cap){
 if(!out||!cap)return 0;
 out[0]=0;
 if(!p||!slot_id)return 0;
 const char *frame_id=p->frame_id;
 int f=ui_frame_lookup(frame_id);if(f<0)return 0;
 for(int i=0;i<g_frames[f].slots;i++){
  if(ml_equal(g_frames[f].slot[i].id,slot_id)){
   if(ml_equal(g_frames[f].slot[i].kind,"passive") && p->item_ids[i][0]){
    for(int prior=0;prior<i;prior++)if(ml_equal(g_frames[f].slot[prior].kind,"passive") &&
      ml_equal(p->item_ids[prior],p->item_ids[i]))return 1; /* empty */
   }
   ml_copy(out,(int)cap,p->item_ids[i]);return 1;
  }
 }
 return 0;
}
int exolab_chassis_item(uint64_t resource,const char *slot,char *out,uint32_t cap){
 return ml_profile_get_item(ml_coop_chassis_profile(resource),slot,out,cap);
}
int exolab_instance_item(HfMod *mod,uint32_t entity,const char *slot,char *out,uint32_t cap){
 MlTurretEntity d;
 return ml_profile_get_item(
    ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),entity,&d)?ml_coop_chassis_profile(d.resource):NULL,
    slot,out,cap);
}
int exolab_crate_ammo_arm(uint64_t weapon,unsigned side){
 const MlArsenalDef *definition=ml_arsenal_find(ml_combat_weapon_id(weapon,side));
 return !definition || (!ml_heat_feed(definition->ammo_type) && !ml_is_plasma_repeater(definition) &&
     definition->ammo_type!=MLA_TESLA_FEED && definition->ammo_type!=MLA_DEFENSIVE);
}
int exolab_crate_item_name(HfMod *mod,uint32_t entity,const char *slot,char *out,uint32_t cap){
 char id[96];
 if(!exolab_instance_item(mod,entity,slot,id,sizeof id) || !id[0])return 0;
 for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,id)){
  ml_copy(out,(int)cap,g_equip[i].name);return 1;
 }
 return 0;
}
static int ml_loadout_get_item(const char *frame_id,const char *slot,char *out,uint32_t cap){
 const unsigned frame=frame_id?ml_coop_frame(frame_id):0;
 return ml_profile_get_item(ml_coop_slot_profile(frame,exolab_local_deploy_slot()),slot,out,cap);
}
static const MlLoadoutApi g_loadout_api={sizeof(MlLoadoutApi),ML_LOADOUT_ABI,ml_loadout_get_item};
ML_EXPORT const MlLoadoutApi*mechlab_get_loadout_api(uint32_t abi){return abi==ML_LOADOUT_ABI?&g_loadout_api:0;}

int exolab_wrench_hooks(void){
 return ml_native_weapon_update && ml_guillotine_type_next;
}

/* Called by the existing native projectile callback on each peer. Never
   synthesize a second projectile if the engine cannot resolve this barrel. */
int exolab_mgl_validate_shot(HfMod *mod,uint64_t resource,uint32_t unit){
 if(!resource || (resource!=ml_mgl_units[0] && resource!=ml_mgl_units[1]))return 1;
 extern int exolab_rig_root_pose(HfMod*,uint32_t,float[16]);
 static uint32_t reports[2][2];
 _Alignas(16) float muzzle[16]={0},root[16]={0};
 uint32_t node=UINT32_MAX;
 const int found=exolab_rig_socket_info(mod,unit,ML_MGL_MUZZLE,&node,muzzle) &&
                 exolab_rig_root_pose(mod,unit,root);
 float distance2=0.f,forward2=0.f;
 for(int i=0;i<3;i++){
  float delta=muzzle[12+i]-root[12+i];
  distance2+=delta*delta;
  forward2+=muzzle[4+i]*muzzle[4+i];
 }
 int ok=found && node!=UINT32_MAX && distance2>.01f && distance2<100.f &&
        forward2>.01f && forward2<100.f;
 unsigned side=resource==ml_mgl_units[1];
 if(__atomic_fetch_add(&reports[side][ok],1u,__ATOMIC_RELAXED)<3)
  HF_API(mod)->log(mod,"EXOLAB MGL-33: %s shot %s unit=%u node=%u muzzle=%.2f,%.2f,%.2f root=%.2f,%.2f,%.2f",
   side?"right":"left",ok?"validated":"blocked",unit,node,(double)muzzle[12],(double)muzzle[13],
   (double)muzzle[14],(double)root[12],(double)root[13],(double)root[14]);
 return ok;
}
