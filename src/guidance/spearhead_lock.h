extern void exolab_arm_problem(const char *,const char *);
#include "../core/ml_player_deploy.h"
/* MLS/FAF-7 Ballista v0.6.9 dual-arm launcher: v0.5.3 30-degree loft guidance preserved. SDK 18
 * and validated game-build 25480438 interface research, NOT Goliath code.
 * This deliberately does not change Goliath, the Spear, or stock Patriot.
 * Hook and net seeking layouts are INTERNAL / UNVERIFIED WITH EXOLAB.
 */
#include <stdint.h>
#include <xmmintrin.h>
#include "spearhead_los_math.h"
#include "ballista_los_physics.h"
#include "ballista_los_body_samples.h"
#include "spearhead_profiles.h"
#include "ballista_fire_latch.h"
#include "ballista_uplink_policy.h"
#include "ballista_exolab_loadout.h"
/* Preserve the old left equipment ID for existing EXOLab loadouts. */
#define SL_LOFT_EQUIP "somethinglurks.weapon.spearhead-loft-left"
#define SL_RIGHT_EQUIP "somethinglurks.weapon.ballista-right"
#define SL_LOFT_ARM_RESOURCE "somethinglurks/exolab/spearhead/waypoint_left_arm"
#define SL_RIGHT_ARM_RESOURCE "somethinglurks/exolab/ballista/waypoint_right_arm"
#define SL_LOFT_MISSILE_RESOURCE "somethinglurks/exolab/spearhead/waypoint_spear_missile"
#define SL_SPEAR_MISSILE UINT64_C(0x1A4323835B84CEA7)
#define SL_SWARM_LEFT "somethinglurks.weapon.swarm57-left"
#define SL_SWARM_RIGHT "somethinglurks.weapon.swarm57-right"
#define SL_WASP_UNIT UINT64_C(0xFFB0F21DCC7B5E15)
#define SL_SWARM_RANGE 180.f
#define SL_SWARM_ACQUIRE .35f
#define SL_SWARM_CAPACITY 36u
#define SL_DEFAULT_MAX_RANGE 350.0f
#define SL_MIN_RANGE 3.0f
#define SL_COS_CONE 0.9781476f /* 12 degrees from the actual weapon aim */
#define SL_DEFAULT_ACQUIRE_S 1.40f
#define SL_DEFAULT_DEAD_ZONE_M 65.0f
/* Per-equipped-launcher targeting profile. This DLL now registers two separate
 * Ballista arms; future guided weapons can implement the same equipment-scoped
 * contract when registered with the shared Guidance Track controller. */
/* Values and pure classification helpers in spearhead_profiles.h. */
/* Future Utility/Passive can apply settings through spearhead_set_targeting.
 * NO_OCCLUSION bit expressly bypasses a connected LOS provider. */
#define SL_TARGET_NO_OCCLUSION 1u
#define SL_TARGET_SETTINGS_MASK SL_TARGET_NO_OCCLUSION
/* Return 1 clear, 0 blocked, negative unknown. Called on game's tick thread. */
typedef int (*SlLineOfSight)(const float from[3],const float target[3],uint32_t target_entity,void *user);
/* Shared baseline for backward-compatible global API, and independent overrides
 * for each registered Ballista arm. A flag records whether an item has
 * explicitly overridden either arm; global changes leave those overrides alone. */
static float sl_default_range=SL_DEFAULT_MAX_RANGE;
static float sl_default_acquire_s=SL_DEFAULT_ACQUIRE_S;
static float sl_config_range=SL_DEFAULT_MAX_RANGE;
static float sl_config_acquire_s=SL_DEFAULT_ACQUIRE_S;
static float sl_weapon_ranges[2]={SL_DEFAULT_MAX_RANGE,SL_DEFAULT_MAX_RANGE};
static float sl_weapon_acquire_s[2]={SL_DEFAULT_ACQUIRE_S,SL_DEFAULT_ACQUIRE_S};
static uint8_t sl_weapon_targeting_custom[2];
/* Weapon-specific danger distance. This launcher owns this independent setting.
 * Future targeter-equipped weapons must use their own equipment ID/settings. */
/* Per-arm settings are applied to the selector for each scan. */
static uint32_t sl_config_profile=SL_PROFILE_HEAVY;
static uint32_t sl_weapon_profiles[2]={SL_PROFILE_HEAVY,SL_PROFILE_HEAVY};
static float sl_weapon_dead_zones[2]={SL_DEFAULT_DEAD_ZONE_M,SL_DEFAULT_DEAD_ZONE_M};
static int sl_selector_slot=-1;
static uint32_t sl_targeting_flags;
/* Independent bypass policy by equipment ID; global API remains compatible. */
static uint32_t sl_weapon_los_bypass[2];
/* Active *piloted chassis* Uplink. This is separate from the exported global
 * sensor flag and arm-specific overrides so a utility cannot clobber them. */
static int sl_uplink_active;
#define SL_UPLINK_CACHE_MAX 24
/* Snapshot the active ship loadout the first time each chassis is piloted.
 * The read-only EXOLab ABI is saved-profile-based, not a deployed-unit API. */
typedef struct SlUplinkChassis {
 uint32_t entity,unit;
 uint8_t granted;
} SlUplinkChassis;
static SlUplinkChassis sl_uplink_chassis[SL_UPLINK_CACHE_MAX];
static uint32_t sl_uplink_cache_cursor;
static float sl_uplink_next_resolve;
static uint32_t sl_uplink_api_warnings;

static int sl_verbose_telemetry;
static float sl_visible_target_offset[3];
static uint32_t sl_visible_offset_entity;
static uint32_t sl_body_sample_successes,sl_body_sample_attempts;
static uint32_t sl_body_sample_log_count;
/* Saved target-body contact point, expressed relative to target root. It is
 * re-tested every sweep and never treated as visibility without a new hit. */
static float sl_last_body_contact_offset[3];
static uint32_t sl_last_body_contact_entity;
static float sl_body_miss_next_log;
static float sl_scan_report_next_log;

static SlLineOfSight sl_los_provider;
static void *sl_los_user;
static int sl_los_warning_logged;
static uint32_t sl_los_reject_count;
/* LOS development-box compatibility: SDK18 still has no public raycast.
 * One optional, explicitly configured world-space AABB proves end-to-end
 * segment occlusion without touching undocumented physics. Disabled by
 * default; it is a TEST BLOCKER, not automatic world terrain acquisition. */
static float sl_los_test_min[3],sl_los_test_max[3];
static int sl_los_test_enabled;
static float sl_los_next_probe_log;
/* Native physics LOS from the included Goliath mod (same engine build).
 * Do not use its address until BOTH original code signatures are matched.
 * Other builds / missing physics world safely retain the old fail-open mode. */
static int sl_native_los_ready,sl_native_los_first_probe;
static uint32_t sl_native_los_queries,sl_native_los_blocked,sl_native_los_unknown;
static uint32_t sl_native_los_budget,sl_native_los_budget_warnings;
static uint32_t sl_native_los_first_hits;
static uint32_t sl_native_los_failure_logs;



typedef struct SlEntity {uint64_t resource; uint32_t entity,unit,network,flags;} SlEntity;
_Static_assert(sizeof(SlEntity)==24,"native descriptor layout");
static const char *const sl_owned_arm[] = {"WeaponDataComponentData", "ProjectileWeaponComponentData", "WeaponMagazineComponentData", "HealthComponentData", NULL};
static const char *const sl_owned_missile[] = {"SeekingMissileComponentData", NULL};
static HfMod *sl_mod;
static uintptr_t sl_game,sl_exe;
static HfFn_UnitNodeWorldPosition sl_position;
static uint64_t sl_loft_arm,sl_right_arm,sl_swarm_arms[2],sl_missiles[4];
/* Build 25480438: keep only the verified Wasp pair, preserving candidate 4 IDs. */
static const uint64_t sl_swarm_donors[]={UINT64_C(0x14CC0DB942F6D7F2)};
#define SL_SWARM_DONORS (sizeof sl_swarm_donors/sizeof sl_swarm_donors[0])
static uint64_t sl_swarm_missile_clones[SL_SWARM_DONORS][2];
static unsigned sl_swarm_ready,sl_swarm_registered;
static int sl_spawn_listener;
static uint64_t sl_source[3];
static uint32_t sl_rule,sl_screen;
static int sl_ready,sl_loft_registered,sl_right_registered,sl_hook,sl_native,sl_reported;
static int sl_screen_shown,sl_menu_blocked;
static HfFn_MagazineRounds sl_rounds_fn;
static HfFn_OwnSpareAmmo sl_spares_fn;
static float sl_reg_retry,sl_age;
static uint32_t sl_arm_live,sl_suit_unit,sl_suit_entity,sl_avatar,sl_target;
static uint32_t sl_launched;

typedef struct SlArmTrack {
 uint32_t weapon,target,last_contact;
 SlFireLatch input;
 int state,aim_valid;
 float rescan,progress,distance,launched_until;
 float contact_offset[3],visible_offset[3],point[3],origin[3],forward[3];
} SlArmTrack;
static SlArmTrack sl_arm_tracks[2];
static float sl_ammo_poll[2];
static int sl_side_has_ammo[2];

typedef struct SlPendingLaunch {
 uint32_t weapon,target,missile,avatar,chassis;
 float launched_at;
} SlPendingLaunch;
static SlPendingLaunch sl_pending_launches[4];

static void sl_reset_track(SlArmTrack *track){
 *track=(SlArmTrack){.weapon=track->weapon,.state=track->weapon?1:0};
}
static void sl_reset_tracks(void){
 for(unsigned i=0;i<2;i++)sl_reset_track(&sl_arm_tracks[i]);
}
static int sl_release_fire_supported;
static HfFn_WeaponApplyReplicatedTrigger sl_replicated_trigger_next;
static int sl_trigger_hook_attempted;

static unsigned sl_release_refusals;

static int sl_input_focused(void){
 unsigned long process=0;
 void *window=GetForegroundWindow();
 return window && GetWindowThreadProcessId(window,&process) && process==GetCurrentProcessId();
}

static int sl_scope_firing;
/* Right-click is a physical input in the v0.6.2 experiment. It is resolved
 * from user32 at runtime; left remains on its proven game-action reader. */
typedef short (__stdcall *SlGetAsyncKeyState)(int);
static SlGetAsyncKeyState sl_get_async_key_state;
static int sl_right_input_checked,sl_right_input_warned;
static uint32_t sl_seen_arms[24],sl_seen_arm_cursor;
static float sl_fallback_arm_scan;
static uint32_t sl_status_log;
/* One local UI-audio state machine, driven by the most advanced arm lock.
 * Locking starts on selection, Locked starts as soon as the lock completes;
 * Lost plays only on deselection. A brief Lost cue is allowed to complete on
 * direct retarget (A -> B) before the next loop starts. */
typedef enum SlAudioPhase {
 SL_AUDIO_SILENT=0, SL_AUDIO_TARGET_LOST=1,
 SL_AUDIO_LOCKING_LOOP=2, SL_AUDIO_LOCKED_LOOP=3
} SlAudioPhase;
static uint32_t sl_audio_reticle_target;
static SlAudioPhase sl_audio_phase;
static float sl_audio_phase_elapsed;
static uint32_t sl_audio_event_logs;
/* PlaySoundA is resolved dynamically from winmm; game Wwise media IDs cannot
 * be used as event IDs. One process-local wave plays at once through WinMM. */
typedef struct SlTargetType {
 uint64_t resource;
 uint32_t armor;
 int32_t health;
 uint8_t target_class; /* 1 heavy, 2 medium, 3 light */
} SlTargetType;
static SlTargetType sl_target_types[128];
static uint32_t sl_type_count,sl_type_reported;
static HfFn_ProjectileFire sl_original_fire;
static uint32_t sl_no_target_logs,sl_missile_logs;

/* Independent game-thread state for every experimental missile. Never reuse
 * a slot while its entity is live. If tracking capacity is reached, leave that
 * missile to native guidance (no unsafe untracked writes). */
#define SL_TRACK_CAPACITY 24u
typedef struct SlMissileTrack {
 uint32_t entity,unit,trial,samples,target_entity;
 float closest_target_m;int target_samples;
 float begin,next,previous[3],last_sample,last_delta_z;
 int have_previous;
 uint32_t seek_dump_stage,seek_missing_logged;
 int climb_initialized,climb_completed,climb_aborted,climb_post_logged;
 uint32_t climb_steps;
 float climb_target_z,climb_start_age,climb_last_step_age;
 float climb_origin_z,climb_origin_x,climb_origin_y,climb_travel_xy,climb_peak_dz;
} SlMissileTrack;
static SlMissileTrack sl_tracks[SL_TRACK_CAPACITY];
static uint32_t sl_track_trials;
/* Persist a short local launch history past projectile removal. The SDK kill
 * event reports a victim and dealer entity; only exact dealer matches count
 * as attribution evidence. Same-victim timing alone is NOT confirmation. */
#define SL_LAUNCH_HISTORY 32u
typedef struct SlLaunchEvent {
 uint32_t missile,target,launcher;
 float launched_at;
} SlLaunchEvent;
static SlLaunchEvent sl_launch_history[SL_LAUNCH_HISTORY];
static uint32_t sl_launch_history_cursor;

static int sl_private_arm(uint64_t resource){
 return resource && (resource==sl_loft_arm||resource==sl_right_arm||
                     resource==sl_swarm_arms[0]||resource==sl_swarm_arms[1]);
}
static int sl_arm_index(uint64_t resource){
 if(!resource)return -1;
 if(resource==sl_loft_arm)return 0;
 if(resource==sl_right_arm)return 1;
 if(resource==sl_swarm_arms[0])return 2;
 if(resource==sl_swarm_arms[1])return 3;
 return -1;
}
static int sl_arm_slot(uint64_t resource){
 const int index=sl_arm_index(resource);
 return index<0?-1:index%2;
}
static int sl_swarm_equipment_slot(const char *id){
 return sl_uplink_string_eq(id,SL_SWARM_LEFT)?0:sl_uplink_string_eq(id,SL_SWARM_RIGHT)?1:-1;
}
static int sl_equipment_slot(const char *equipment_id){
 if(!equipment_id)return -1;
 const char *names[2]={SL_LOFT_EQUIP,SL_RIGHT_EQUIP};
 for(int j=0;j<2;j++){
  unsigned i=0;
  while(i<120&&names[j][i]&&equipment_id[i]==names[j][i])i++;
  if(i<120&&!names[j][i]&&!equipment_id[i])return j;
 }
 return -1;
}
/* The native target selector runs serially on the game thread. The caller
 * supplies one arm's settings and contact cache for each scan. */
static void sl_configure_selector(int slot){
 sl_selector_slot=slot;
 sl_config_profile=sl_weapon_profiles[slot];
 sl_config_range=sl_uplink_range(sl_weapon_ranges[slot],sl_uplink_active);
 sl_config_acquire_s=sl_uplink_acquire(sl_weapon_acquire_s[slot],sl_uplink_active);
}
static int sl_missile_index(uint64_t resource){
 if(resource)for(unsigned i=0;i<4;i++)if(resource==sl_missiles[i])return (int)i;
 return -1;
}
static int sl_private_missile(uint64_t resource){return sl_missile_index(resource)>=0;}
static void sl_copy(void *dest,const void *src,unsigned len) {unsigned char *d=dest;const unsigned char *s=src;for(unsigned i=0;i<len;i++)d[i]=s[i];}
static float sl_sqrt(float value){return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(value)));}
static int sl_valid(float value){return value>=-100000.f && value<=100000.f;}
/* DLL exports are deliberately tiny. Other mods can use GetProcAddress to
 * change settings at run time without depending on native seeker memory.
 * Call from the game thread; caller must restore defaults if it unequips.
 * LOS provider belongs to caller; unregister it before that DLL unloads. */
__declspec(dllexport) int spearhead_set_targeting(float range_m,float acquire_s,uint32_t flags){
 if(!(range_m>=20.f&&range_m<=800.f) || !(acquire_s>=0.05f&&acquire_s<=10.f) ||
    (flags&~SL_TARGET_SETTINGS_MASK))return 0;
 sl_default_range=range_m;sl_default_acquire_s=acquire_s;sl_targeting_flags=flags;
 for(int i=0;i<2;i++)if(!sl_weapon_targeting_custom[i]){
  sl_weapon_ranges[i]=range_m;sl_weapon_acquire_s[i]=acquire_s;
 }
 sl_reset_tracks();
 return 1;
}
__declspec(dllexport) int spearhead_get_targeting(float *max_range_m,float *acquire_s,uint32_t *flags){
 if(!max_range_m||!acquire_s||!flags)return 0;
 *max_range_m=sl_default_range;*acquire_s=sl_default_acquire_s;*flags=sl_targeting_flags;
 return 1;
}
/* Individual guidance timing and range for each Ballista arm. These are
 * true overrides: future global targeting changes do not replace them.
 * Call reset on unequip to inherit global defaults again. Changing the
 * selected arm's tuning safely invalidates any existing lock. */
__declspec(dllexport) int spearhead_set_weapon_targeting(const char *equipment_id,float range_m,float acquire_s){
 int slot=sl_equipment_slot(equipment_id);
 if(slot<0||!(range_m>=20.f&&range_m<=800.f)||!(acquire_s>=0.05f&&acquire_s<=10.f))return 0;
 sl_weapon_ranges[slot]=range_m;sl_weapon_acquire_s[slot]=acquire_s;
 sl_weapon_targeting_custom[slot]=1;
 sl_reset_track(&sl_arm_tracks[slot]);
 return 1;
}
__declspec(dllexport) int spearhead_get_weapon_targeting(const char *equipment_id,float *range_m,float *acquire_s){
 int slot=sl_equipment_slot(equipment_id);
 if(slot<0||!range_m||!acquire_s)return 0;
 *range_m=sl_weapon_ranges[slot];*acquire_s=sl_weapon_acquire_s[slot];return 1;
}
__declspec(dllexport) int spearhead_reset_weapon_targeting(const char *equipment_id){
 int slot=sl_equipment_slot(equipment_id);
 if(slot<0)return 0;
 sl_weapon_targeting_custom[slot]=0;
 sl_weapon_ranges[slot]=sl_default_range;
 sl_weapon_acquire_s[slot]=sl_default_acquire_s;
 sl_reset_track(&sl_arm_tracks[slot]);
 return 1;
}
/* A whole-guidance sensor switch for future chassis-wide equipment. Unlike
 * the older global setter, it leaves ranges and acquisition times untouched. */
__declspec(dllexport) int spearhead_set_sensor_override(int enabled){
 if(enabled!=0&&enabled!=1)return 0;
 uint32_t next=(sl_targeting_flags&~SL_TARGET_NO_OCCLUSION) |
  (enabled?SL_TARGET_NO_OCCLUSION:0u);
 if(sl_targeting_flags!=next){sl_targeting_flags=next;sl_reset_tracks();}
 return 1;
}
__declspec(dllexport) int spearhead_get_sensor_override(int *enabled){
 if(!enabled)return 0;
 *enabled=(sl_targeting_flags&SL_TARGET_NO_OCCLUSION)?1:0;return 1;
}
/* Game-thread settings for future sensor-array equipment. The shared legacy
 * NO_OCCLUSION bit still overrides both arms, preserving API compatibility. */
__declspec(dllexport) int spearhead_set_weapon_los_bypass(const char *equipment_id,int enabled){
 int slot=sl_equipment_slot(equipment_id);
 if(slot<0||(enabled!=0&&enabled!=1))return 0;
 if(sl_weapon_los_bypass[slot]!=(uint32_t)enabled){
  sl_weapon_los_bypass[slot]=(uint32_t)enabled;
  sl_reset_track(&sl_arm_tracks[slot]);
 }
 return 1;
}
__declspec(dllexport) int spearhead_get_weapon_los_bypass(const char *equipment_id,int *enabled){
 int slot=sl_equipment_slot(equipment_id);
 if(slot<0||!enabled)return 0;
 *enabled=(int)sl_weapon_los_bypass[slot];return 1;
}
__declspec(dllexport) int spearhead_set_diagnostics(int enabled){
 if(enabled!=0&&enabled!=1)return 0;
 sl_verbose_telemetry=enabled;
 if(sl_mod)HF_API(sl_mod)->log(sl_mod,"BALLISTA TELEMETRY: per-frame missile diagnostics %s",enabled?"ENABLED":"DISABLED");
 return 1;
}
static uint32_t sl_effective_los_flags(void){
 return sl_targeting_flags | (sl_uplink_active==1?SL_TARGET_NO_OCCLUSION:0u) | ((sl_selector_slot>=0&&sl_selector_slot<=1&&sl_weapon_los_bypass[sl_selector_slot])?SL_TARGET_NO_OCCLUSION:0u);
}
/* Equipment-ID-scoped Dead Zone configuration. Only the two registered Ballista
 * IDs are supported by this DLL; unrelated weapon IDs are rejected rather than
 * silently inheriting a shared threshold. Future weapon modules can use the
 * same per-equipment-ID integration pattern. Call on the game thread.
 * 0m disables the warning; the threshold does not inhibit firing. */
/* ABI-compatible old exports: the original left ID remains valid and a new
 * right equipment ID may be configured independently, on the game thread. */
__declspec(dllexport) int spearhead_set_weapon_dead_zone(const char *equipment_id,float distance_m){
 int slot=sl_equipment_slot(equipment_id);
 if(slot<0||!(distance_m>=0.f&&distance_m<=800.f))return 0;
 sl_weapon_dead_zones[slot]=distance_m;
 return 1;
}
__declspec(dllexport) int spearhead_get_weapon_dead_zone(const char *equipment_id,float *distance_m){
 int slot=sl_equipment_slot(equipment_id);
 if(!distance_m||slot<0)return 0;
 *distance_m=sl_weapon_dead_zones[slot];
 return 1;
}
__declspec(dllexport) int spearhead_set_weapon_target_profile(const char *equipment_id,uint32_t profile){
 int slot=sl_equipment_slot(equipment_id);
 if(slot<0||profile<SL_PROFILE_HEAVY||profile>SL_PROFILE_CHAFF)return 0;
 if(sl_weapon_profiles[slot]!=profile){
  sl_weapon_profiles[slot]=profile;
  sl_reset_track(&sl_arm_tracks[slot]);
 }
 return 1;
}
__declspec(dllexport) int spearhead_get_weapon_target_profile(const char *equipment_id,uint32_t *profile){
 int slot=sl_equipment_slot(equipment_id);
 if(!profile||slot<0)return 0;
 *profile=sl_weapon_profiles[slot];
 return 1;
}
__declspec(dllexport) int spearhead_set_los_provider(SlLineOfSight provider,void *user){
 sl_los_provider=provider;sl_los_user=provider?user:NULL;sl_los_warning_logged=0;
 sl_los_next_probe_log=0.f;
 sl_reset_tracks();
 return 1;
}
/* Opt-in, developer-only LOS proof: one AABB in WORLD coordinates.
 * Both NULL => clear the box. This is not a terrain raycast.
 * A sensor's NO_OCCLUSION flag bypasses BOTH this test and any provider. */
__declspec(dllexport) int spearhead_set_los_test_box(const float minimum[3],const float maximum[3]){
 if(!minimum&&!maximum){
  sl_los_test_enabled=0;sl_los_next_probe_log=0.f;
  sl_reset_tracks();
  return 1;
 }
 if(!minimum||!maximum)return 0;
 for(unsigned i=0;i<3;i++){
  if(!(minimum[i]>=-100000.f&&minimum[i]<=100000.f) ||
     !(maximum[i]>=-100000.f&&maximum[i]<=100000.f) ||
     !(maximum[i]-minimum[i]>=0.10f))return 0;
 }
 for(unsigned i=0;i<3;i++){
  sl_los_test_min[i]=minimum[i];sl_los_test_max[i]=maximum[i];
 }
 sl_los_test_enabled=1;sl_los_next_probe_log=0.f;
 sl_reset_tracks();
 return 1;
}
/* Implemented below sl_descriptor, where the safe entity lookup is available. */
static int sl_native_los_clear(HfMod *mod,const float from[3],const float to[3],uint32_t entity,int require_body_hit,float hit_point[3]);
static void sl_los_probe_log(HfMod *mod,const float from[3],const float to[3],uint32_t entity,const char *state){
 /* Candidate rate limit: once per 2 seconds, not per NPC/per scan/tick. */
 if(!sl_verbose_telemetry||sl_age<sl_los_next_probe_log)return;
 sl_los_next_probe_log=sl_age+2.f;
 HF_API(mod)->log(mod,
  "EXOLAB SPEARHEAD LOS PROBE: entity=%u verdict=%s origin=(%.2f,%.2f,%.2f) target=(%.2f,%.2f,%.2f) test_box=%u provider=%u bypass=%u rejected_total=%u",
  entity,state,(double)from[0],(double)from[1],(double)from[2],
  (double)to[0],(double)to[1],(double)to[2],
  (unsigned)sl_los_test_enabled,(unsigned)(sl_los_provider!=NULL),
  (unsigned)((sl_effective_los_flags()&SL_TARGET_NO_OCCLUSION)!=0),sl_los_reject_count);
}
static int sl_line_clear(HfMod *mod,const float from[3],const float to[3],uint32_t entity){
 if(sl_effective_los_flags()&SL_TARGET_NO_OCCLUSION){
  sl_los_probe_log(mod,from,to,entity,"SENSOR_BYPASS");return 1;
 }
 if(sl_los_test_enabled&&sl_segment_hits_box(from,to,sl_los_test_min,sl_los_test_max)){
  sl_los_reject_count++;
  sl_los_probe_log(mod,from,to,entity,"TEST_BOX_BLOCKED");return 0;
 }
 /* Third-party providers override our native LOS when explicitly installed. */
 if(sl_los_provider){
  int result=sl_los_provider(from,to,entity,sl_los_user);
  if(result==0){sl_los_reject_count++;sl_los_probe_log(mod,from,to,entity,"PROVIDER_BLOCKED");return 0;}
  sl_los_probe_log(mod,from,to,entity,result>0?"PROVIDER_CLEAR":"PROVIDER_UNKNOWN");
  return result>0;
 }
 if(sl_native_los_ready){
  int result=sl_native_los_clear(mod,from,to,entity,0,NULL);
  if(result==0){sl_los_reject_count++;sl_los_probe_log(mod,from,to,entity,"NATIVE_TERRAIN_BLOCKED");return 0;}
  if(result==1){sl_los_probe_log(mod,from,to,entity,"NATIVE_CLEAR");return 1;}
  /* Budget depletion is not evidence of clear LOS. Never authorize a lock
   * through cover merely because earlier candidates exhausted the sweep. */
  if(result==-2){sl_los_probe_log(mod,from,to,entity,"NATIVE_BUDGET_SKIPPED");return 0;}
  sl_native_los_unknown++;
  sl_los_probe_log(mod,from,to,entity,"NATIVE_QUERY_UNKNOWN");return 0;
 }
 if(!sl_los_warning_logged++)HF_API(mod)->log(mod,
  "BALLISTA LOS: native raycast signature not verified; lock requires a verified sightline");
 sl_los_probe_log(mod,from,to,entity,"NO_NATIVE_PIN");
 return 0;
}

static int sl_ptr(HfMod *mod,uintptr_t where,uintptr_t *result){
 uintptr_t p=0; if(HF_API(mod)->read(where,&p,8)||p<0x10000 || p>UINT64_C(0x00007FFFFFFFFFFF))return 0;
 *result=p;return 1;
}
/* Native hash table is treated as read-only. Verify every result against its
 * owning descriptor before using it. The caller caps all array indices. */
static int sl_lookup(HfMod *mod,uintptr_t map,uint32_t id,uint32_t *value){
 uint8_t h[20];if(!id||HF_API(mod)->read(map,h,20))return 0;
 uint64_t start=0;uint32_t count=0,unused=0,mult=0;
 sl_copy(&start,h,8);sl_copy(&count,h+8,4);sl_copy(&unused,h+12,4);sl_copy(&mult,h+16,4);
 if(start<0x10000||start>UINT64_C(0x00007FFFFFFFFFFF)||!count||count>1048576)return 0;
 uint32_t p=id*mult;uint32_t limit=count<1024?count:1024;
 for(uint32_t k=0;k<limit;k++){
  uint32_t kv[2];uintptr_t addr=(uintptr_t)start+((uint64_t)(p+k)%count)*8;
  if(HF_API(mod)->read(addr,kv,sizeof kv))return 0;
  if(kv[0]==id){*value=kv[1];return kv[1]!=0xFFFFFFFFu;}
  if(kv[0]==unused)return 0;
 }return 0;
}
static int sl_descriptor(HfMod *mod,uint32_t id,SlEntity *out){
 HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
 const uint8_t *address=id&&id!=UINT32_MAX&&describe?describe(id):NULL;
 return address&&!HF_API(mod)->read((uintptr_t)address,out,sizeof *out)&&out->entity==id;
}
/* A hit belonging to this mech must not hide the target. The native query
 * already excludes the chassis; some attached weapon units have separate
 * actors, so those are skipped and the ray continues beyond them. */
static int sl_piloting_this_arm(HfMod *mod,uint32_t arm,uint32_t *suit);
static int sl_native_los_own_unit(HfMod* mod,uint32_t hit_unit){
 if(!hit_unit)return 0; /* 0 may represent TERRAIN: never ignore it. */
 if(hit_unit==sl_suit_unit)return 1;
 SlEntity avatar;
 if(sl_avatar&&sl_descriptor(mod,sl_avatar,&avatar)&&hit_unit==avatar.unit)return 1;
 for(unsigned i=0;i<24;i++){
  if(!sl_seen_arms[i])continue;
  SlEntity gun;uint32_t parent=0;
  if(sl_descriptor(mod,sl_seen_arms[i],&gun)&&sl_private_arm(gun.resource)&&
     gun.unit==hit_unit&&sl_piloting_this_arm(mod,gun.entity,&parent)&&parent==sl_suit_unit)return 1;
 }
 return 0;
}
/* Query HELLDIVERS 2's closest-hit Havok engine routine, discovered and
 * guarded in XS1 Goliath (which uses this exact game build). Return 0/1 for
 * a measured result, -1 for unavailable/stale/invalid data. We intentionally
 * neither patch any physics records nor use a game-wide HUD operation. */
static int sl_native_los_clear(HfMod* mod,const float from[3],const float to[3],uint32_t entity,int require_body_hit,float hit_point[3]){
 const HfApi* api=HF_API(mod);
 if(!sl_native_los_ready||!sl_game||!sl_exe||!sl_suit_unit||!entity)return -1;
 SlEntity target;
 if(!sl_descriptor(mod,entity,&target)||!target.unit||target.network>=0x7fff)return -1;
 uintptr_t world=0,physics=0;
 if(!sl_ptr(mod,sl_game+0x346BFA0,&world)){
  if(sl_native_los_failure_logs++<4)api->log(mod,"BALLISTA LOS UNAVAILABLE: main-world pointer not readable");
  return -1;
 }
 uint32_t world_id=4;
 for(uint32_t i=0;i<4;i++){
  uintptr_t candidate=0;
  if(!api->read(sl_exe+0x27BAB30+(uintptr_t)i*8,&candidate,8)&&candidate==world){world_id=i;break;}
 }
 if(world_id>=4||!sl_ptr(mod,sl_exe+0x27BA870+(uintptr_t)world_id*0xB0+0x20,&physics)){
  if(sl_native_los_failure_logs++<4)api->log(mod,
    "BALLISTA LOS UNAVAILABLE: physics-world resolution failed world_id=%u pointer_ok=%u",
    world_id,(unsigned)(world_id<4));
  return -1;
 }
 float ray[3],start[3],distance2=0;
 for(int i=0;i<3;i++){
  if(!sl_valid(from[i])||!sl_valid(to[i]))return -1;
  ray[i]=to[i]-from[i];start[i]=from[i];distance2+=ray[i]*ray[i];
 }
 if(!(distance2>0.0025f&&distance2<=810.f*810.f))return -1;
 float remain=sl_sqrt(distance2);
 for(int i=0;i<3;i++)ray[i]/=remain;
 BallistaRayFn raycast=(BallistaRayFn)(sl_exe+0x7F4590);
 /* Bound the work on dense maps. Reset for each 100 ms acquisition sweep. */
 for(int pass=0;pass<12;pass++){
  if(sl_native_los_budget==0){
   if(sl_verbose_telemetry&&sl_native_los_budget_warnings++<3)
    api->log(mod,"BALLISTA LOS BUDGET: 48 native queries per acquisition sweep reached; remaining candidates SKIPPED");
   return -2;
  }
  sl_native_los_budget--;sl_native_los_queries++;
  BallistaPhysicsHit hit={0};
  uint32_t count=raycast(world_id,start,ray,remain,1,5,0x6AC38F0Cu,0x80000001u,sl_suit_unit,&hit,1);
  if(!sl_native_los_first_probe++)api->log(mod,
   "BALLISTA LOS PHYSICS: world=%u hits=%u hit_unit=%u distance=%.3f ray_length=%.3f [native closest-hit]",
   world_id,count,hit.unit,(double)hit.distance,(double)remain);
  int own=count==1&&sl_native_los_own_unit(mod,hit.unit);
  int result=require_body_hit?ballista_los_body_hit_policy(count,&hit,remain,target.unit,own):
   ballista_los_hit_policy(count,&hit,remain,target.unit,own);
  if(require_body_hit&&result==1&&count==1&&hit.unit==target.unit&&hit_point){
   for(int i=0;i<3;i++)hit_point[i]=sl_valid(hit.point[i])?hit.point[i]:to[i];
  }
  if(result==1)return 1;
  if(result==0){
   sl_native_los_blocked++;
   if(sl_verbose_telemetry&&!require_body_hit&&sl_native_los_first_hits++<12)api->log(mod,
    "BALLISTA LOS HIT: target=%u blocker_unit=%u hit_distance=%.2fm ray_remaining=%.2fm normal=(%.2f,%.2f,%.2f) total_queries=%u",
    entity,hit.unit,(double)hit.distance,(double)remain,
    (double)hit.normal[0],(double)hit.normal[1],(double)hit.normal[2],sl_native_los_queries);
   return 0;
  }
  if(result<0)return -1;
  float advance=hit.distance+0.08f;
  if(advance>=remain)return 1;
  for(int i=0;i<3;i++)start[i]+=ray[i]*advance;
  remain-=advance;
 }
 return -1;
}
/* Three targeting classes derived from the static enemy health/armor record.
 * Preserve the EXACT v0.5.9 heavy eligibility predicate for Spearhead.
 * These are prototype gameplay tiers, not canonical enemy display names:
 *   HEAVY -> heavy only
 *   ELITE -> heavy + medium
 *   CHAFF -> medium + light
 * The medium/light boundary will be calibrated against test logs, and may be
 * overridden with explicit class metadata for future enemy types. */
static uint32_t sl_target_class(HfMod *mod,uint64_t resource){
 if(!resource)return 0;
 for(uint32_t i=0;i<sl_type_count;i++)
  if(sl_target_types[i].resource==resource)return sl_target_types[i].target_class;
 const HfHealth *h=hf_record(mod,resource,HfHealth);
 uint32_t armor=h?h->armor_118:0;
 int32_t hp=h?h->health:0;
 if(!h||armor>16||hp<=0||hp>=1000000)return 0;
 uint32_t tier=sl_profile_classify(armor,hp);
 if(sl_type_count<128)
  sl_target_types[sl_type_count++]=(SlTargetType){resource,armor,hp,(uint8_t)tier};
 if(sl_type_reported++<48)HF_API(mod)->log(mod,
  "EXOLAB SPEARHEAD PROFILE: enemy_type=%016llx armor=%u base_hp=%d tier=%s",
  (unsigned long long)resource,armor,hp,
  tier==SL_PROFILE_HEAVY?"HEAVY":tier==SL_PROFILE_ELITE?"MEDIUM":"LIGHT");
 return tier;
}
static int sl_profile_accepts(HfMod *mod,uint64_t resource){
 uint32_t tier=sl_target_class(mod,resource);
 if(!tier)return 0;
 return sl_profile_permits(sl_config_profile,tier);
}
/* Remember private arm instances at spawn, including while the suit is empty.
 * The old input-driven discovery prevented hands-free automatic scanning. */
static void sl_remember_arm(uint32_t id){
 if(!id)return;
 for(unsigned i=0;i<24;i++)if(sl_seen_arms[i]==id)return;
 sl_seen_arms[sl_seen_arm_cursor++%24]=id;
}
static int sl_faction(HfMod *mod,uint32_t entity,uint32_t *flags){
 uintptr_t m,rows;uint32_t i;
 if(!sl_ptr(mod,sl_game+0x3326CB8,&m)||!sl_lookup(mod,m+0x12050,entity,&i)||i>0xFFFFF||!sl_ptr(mod,m+0x12078,&rows))return 0;
 return !HF_API(mod)->read(rows+(uintptr_t)i*4,flags,4)&&*flags!=0;
}
static uint32_t sl_local_avatar(HfMod *mod){
 uintptr_t players,user;uint64_t local=0;uint32_t n;
 const HfApi *api=HF_API(mod);
 if(!api->entity_of_network||!sl_ptr(mod,sl_game+0x3326468,&players)||
  !sl_ptr(mod,sl_game+0x347CEF0,&user)||api->read(user+0xB398,&local,8)||
  !local||api->read(players+0x84,&n,4)||n>4)return 0;
 for(uint32_t i=0;i<n;i++){
  uint64_t peer=0;uint32_t network=0;SlEntity d;
  if(api->read(players+0x2C8+i*0x38,&peer,8)||peer!=local||
   api->read(players+0x3A8+i*0x20,&network,4)||network>=0x7FFF)continue;
  uint32_t avatar=api->entity_of_network(mod,network);
  if(sl_descriptor(mod,avatar,&d)&&d.network==network&&
   d.resource==UINT64_C(0x4D1C334D294DFA97))return avatar;
 }
 return 0;
}
static int sl_piloting_this_arm(HfMod *mod,uint32_t arm,uint32_t *suit){
 uintptr_t attached,rows,seat,seat_rows;
 uint32_t index,sit_index,pilot=sl_local_avatar(mod);SlEntity gun,vehicle;
 if(!pilot||!sl_descriptor(mod,arm,&gun)||!sl_private_arm(gun.resource)||!(gun.flags&1)||
  !sl_ptr(mod,sl_game+0x3326698,&attached)||!sl_lookup(mod,attached+0x18,arm,&index)||index>0x3FFF||
  !sl_ptr(mod,attached+0x38,&rows))return 0;
 uint32_t parent=0;
 if(HF_API(mod)->read(rows+(uintptr_t)index*0xAC,&parent,4)||!parent||
  !sl_ptr(mod,sl_game+0x3326D78,&seat)||!sl_lookup(mod,seat+0x20,pilot,&sit_index)||sit_index>1024||
  !sl_ptr(mod,seat+0x48,&seat_rows))return 0;
 uint32_t vehicle_id=0;
 if(HF_API(mod)->read(seat_rows+(uintptr_t)sit_index*64,&vehicle_id,4)||
  !sl_descriptor(mod,vehicle_id,&vehicle)||vehicle.unit!=parent)return 0;
 *suit=parent;sl_avatar=pilot;sl_suit_entity=vehicle_id;return 1;
}
/* The Uplink is an Auxiliary Utility (utility.2) chosen in the EXOLab
 * loadout menu. Only Scout/Soldier chassis with a physically mounted Ballista
 * can receive its effect. No model, no native unit/mount edits. */
static void sl_uplink_set(HfMod *mod,int enabled){
 if(sl_uplink_active==enabled)return;
 sl_uplink_active=enabled;
 sl_reset_tracks();
 float range=sl_uplink_range(sl_default_range,enabled);
 float acquire=sl_uplink_acquire(sl_default_acquire_s,enabled);
 HF_API(mod)->log(mod,"BALLISTA UPLINK: %s active_chassis=%u/%u effective_range=%.1fm lock_time=%.2fs terrain_los=%s",
  enabled?"ACTIVE":"INACTIVE",sl_suit_entity,sl_suit_unit,
  (double)range,(double)acquire,enabled==1?"BYPASS":"REQUIRED");
}
static void sl_uplink_reset_mission(HfMod *mod){
 for(unsigned i=0;i<SL_UPLINK_CACHE_MAX;i++)sl_uplink_chassis[i]=(SlUplinkChassis){0};
 sl_uplink_cache_cursor=0;
 sl_uplink_next_resolve=0;
 sl_uplink_set(mod,0);
}
static void sl_uplink_sync(HfMod *mod,uint32_t chassis_entity,uint32_t chassis_unit){
 if(!chassis_entity||!chassis_unit){sl_uplink_set(mod,0);return;}
 for(unsigned i=0;i<SL_UPLINK_CACHE_MAX;i++){
  if(sl_uplink_chassis[i].entity==chassis_entity&&sl_uplink_chassis[i].unit==chassis_unit){
   sl_uplink_set(mod,sl_uplink_chassis[i].granted);
   return;
  }
 }
 /* Only EXOLab chassis classes are eligible. Never infer a granted Utility
  * merely because the player happens to have a Ballista equipped. */
 SlEntity vehicle={0};
 const HfApi *api=HF_API(mod);
 if(!sl_descriptor(mod,chassis_entity,&vehicle)||vehicle.unit!=chassis_unit||!api->resource_hash){
  sl_uplink_set(mod,0);return;
 }
 if(sl_age<sl_uplink_next_resolve){sl_uplink_set(mod,0);return;}
 sl_uplink_next_resolve=sl_age+0.75f;
 char selected[96]={0};
 if(!exolab_instance_item(mod,chassis_entity,"utility.2",selected,sizeof selected)){
  sl_uplink_set(mod,0);return;
 }
 int granted=sl_uplink_string_eq(selected,ML_U_WATCHMAN)?2:sl_uplink_string_eq(selected,SL_UPLINK_EQUIPMENT_ID);
 unsigned slot=sl_uplink_cache_cursor++%SL_UPLINK_CACHE_MAX;
 sl_uplink_chassis[slot]=(SlUplinkChassis){chassis_entity,chassis_unit,(uint8_t)granted};
 api->log(mod,"BALLISTA UPLINK: chassis equipment snapshot entity=%u unit=%u utility.2=%s granted=%d",
  chassis_entity,chassis_unit,selected[0]?selected:"[EMPTY]",granted);
 sl_uplink_set(mod,granted);
}
static int sl_left_held(HfMod *mod,int *held){
 uintptr_t device;uint8_t value=0;
 if(!sl_ptr(mod,sl_game+0x347CF18,&device)||HF_API(mod)->read(device+808+32*(4*97+9),&value,1))return 0;
 *held=value!=0;return 1;
}
/* The validated game-action bit above belongs to the LEFT fire action.
 * Using it for the right launcher caused all native RMB fire callbacks to
 * be rejected. SDK18 does not expose an equivalent right-arm action state.
 * Read physical RMB for this test instead of guessing an input memory offset;
 * future configurable EXOLab binds can replace this reader. */
static int sl_fire_button_held(HfMod *mod,int slot,int *held){
 extern int exolab_pad_key(unsigned);
 if(held && (slot==0 || slot==1) && exolab_pad_key(slot+1)){*held=1;return 1;}
 if(slot==0)return sl_left_held(mod,held);
 if(slot!=1||!held)return 0;
 if(!sl_right_input_checked){
  sl_right_input_checked=1;
  void *library=GetModuleHandleA("user32.dll");
  if(!library){
   void *kernel=GetModuleHandleA("kernel32.dll");
   typedef void* (*SlLoadLibrary)(const char*);
   SlLoadLibrary load=kernel?(SlLoadLibrary)GetProcAddress(kernel,"LoadLibraryA"):NULL;
   if(load)library=load("user32.dll");
  }
  if(library)sl_get_async_key_state=(SlGetAsyncKeyState)GetProcAddress(library,"GetAsyncKeyState");
  HF_API(mod)->log(mod,sl_get_async_key_state?
   "BALLISTA INPUT: RIGHT uses physical RMB (VK_RBUTTON) with release-to-fire":
   "BALLISTA INPUT: GetAsyncKeyState unavailable; right launcher remains gated safely");
 }
 if(!sl_get_async_key_state){
  if(sl_right_input_warned++<3)HF_API(mod)->log(mod,"BALLISTA INPUT: right held state not readable");
  return 0;
 }
 *held=(sl_get_async_key_state(2)&(short)0x8000)!=0;
 return 1;
}
#include "ballista_targeting.h"

static int sl_acknowledge(HfMod *mod,void *manager,uint32_t weapon,uint32_t unit){
 uintptr_t base=(uintptr_t)manager,table,descriptors,entry;uint32_t index;SlEntity d;float timing[2];
 if(!sl_lookup(mod,base+0x50,weapon,&index)||index>0xFFFFF||
  !sl_ptr(mod,base+0x78,&table)||!sl_ptr(mod,base+0x68,&descriptors)||
  !sl_ptr(mod,descriptors+(uintptr_t)index*8,&entry)||
  HF_API(mod)->read(entry,&d,sizeof d)||d.entity!=weapon||d.unit!=unit||
  HF_API(mod)->read(table+(uintptr_t)index*0xA8+8,timing,sizeof timing))return 0;
 if(!sl_valid(timing[0])||timing[1]<0||timing[1]>30)return 0;
 float next=timing[0]+(timing[1]>0.01f?timing[1]:0.05f);
 uint8_t off=0;
 if(HF_API(mod)->write(table+(uintptr_t)index*0xA8+8,&next,4)||
  HF_API(mod)->write(table+(uintptr_t)index*0xA8+0x11,&off,1))return 0;
 return 1;
}
/* The target is written/replicated BEFORE the loft phase. Guidance is held
 * off for the short ejection and climb; the engine takes over on hand-off.
 * If native motion is unavailable, fall back to the verified direct seeker. */
static int sl_menu_is_open(HfMod *mod);
#include "ballista_missiles.h"
#include "ballista_swarm.h"

#include "ballista_hud.h"

static int sl_find_piloted_arm(HfMod *mod,uint32_t *parent){
 if(sl_arm_live && sl_piloting_this_arm(mod,sl_arm_live,parent))return 1;
 for(unsigned i=0;i<24;i++)if(sl_seen_arms[i] && sl_piloting_this_arm(mod,sl_seen_arms[i],parent)){
  sl_arm_live=sl_seen_arms[i];return 1;
 }
 /* Infrequent fallback for clients missing arm-spawn callbacks. */
 if(sl_fallback_arm_scan>0.f)return 0;
 sl_fallback_arm_scan=0.75f;
 uintptr_t health,list;uint32_t count=0;
 if(!sl_ptr(mod,sl_game+0x3326688,&health)||
  HF_API(mod)->read(health+0x1020,&count,4)||count>20000||
  !sl_ptr(mod,health+0x1048,&list))return 0;
 for(uint32_t i=0;i<count&&i<6000;i++){
  uintptr_t ptr;SlEntity d;
  if(!sl_ptr(mod,list+(uintptr_t)i*8,&ptr)||HF_API(mod)->read(ptr,&d,sizeof d)||!sl_private_arm(d.resource))continue;
  sl_remember_arm(d.entity);
  if(sl_piloting_this_arm(mod,d.entity,parent)){sl_arm_live=d.entity;return 1;}
 }
 return 0;
}
static uint32_t sl_guided_in_slot(HfMod *mod,uint32_t chassis,int side,int *swarm){
 HfMountManager *mounts=hf_global_MountManager(mod);
 const HfApi *api=HF_API(mod);
 uintptr_t rows;
 uint32_t index,weapon;
 SlEntity arm;
 if(!mounts || !sl_lookup(mod,(uintptr_t)mounts+0x20,chassis,&index) ||
    api->read((uintptr_t)&mounts->records,&rows,sizeof rows) || !rows ||
    api->read(rows+24ull*index+4u*side,&weapon,sizeof weapon) ||
    !sl_descriptor(mod,weapon,&arm) || sl_arm_slot(arm.resource)!=side)return 0;
 *swarm=sl_arm_index(arm.resource)>=2;
 if(*swarm && !(sl_swarm_ready&(1u<<side)))return 0;
 return weapon;
}
static void sl_tick_arm(HfMod *mod,SlArmTrack *track,int side,float dt){
 int pressed=0,known=0;
 if(!sl_fire_button_held(mod,side,&pressed)){
  sl_reset_track(track);track->state=5;return;
 }
 sl_ammo_poll[side]-=dt;
 if(sl_ammo_poll[side]<=0.f){
  sl_side_has_ammo[side]=sl_arm_ammo(mod,track->weapon,&known);
  sl_ammo_poll[side]=.18f;
 }
 if(!sl_side_has_ammo[side]){
  sl_reset_track(track);track->state=6;return;
 }
 const int released=sl_fire_latch_poll(&track->input,pressed,track->state==3 && track->target);
 if(!pressed){
  if(released){
   if(sl_fire_locked_release(mod,track->weapon,track->target)){
    track->state=4;
    track->launched_until=sl_age+.30f;
    return;
   }
   if(sl_release_refusals++<12)HF_API(mod)->log(mod,"EXOLAB SPEARHEAD LOCK: release refused arm=%u target=%u",track->weapon,track->target);
  }
  if(track->state!=4 || sl_age>=track->launched_until)sl_reset_track(track);
  return;
 }
 if(track->state==4){sl_reset_track(track);track->input.down=1;}
 sl_configure_selector(side);
 track->aim_valid=sl_aim(mod,track->weapon,track->origin,track->forward);
 if(!track->aim_valid){
  sl_reset_track(track);track->input.down=1;track->state=5;return;
 }
 track->rescan-=dt;
 float point[3];
 /* Retain a completed lock while the trigger is held, even if the pilot
  * aims the other launcher elsewhere. A lost target restarts acquisition. */
 if(track->state==3 && sl_valid_target(mod,track->target,point)){
  float distance2=0.f;
  for(unsigned i=0;i<3;i++){
   point[i]+=track->visible_offset[i];
   const float delta=point[i]-track->origin[i];
   distance2+=delta*delta;
  }
  if(track->rescan<=0.f)sl_native_los_budget=48;
  if(distance2<=sl_config_range*sl_config_range &&
     (track->rescan>0.f || sl_line_clear(mod,track->origin,point,track->target))){
   if(track->rescan<=0.f)track->rescan=.10f;
   track->distance=sl_sqrt(distance2);
   sl_copy(track->point,point,sizeof track->point);
   return;
  }
 }
 if(track->state==3){track->target=0;track->progress=0.f;track->rescan=0.f;}
 if(track->rescan<=0.f){
  sl_target=track->target;
  sl_last_body_contact_entity=track->last_contact;
  sl_copy(sl_last_body_contact_offset,track->contact_offset,sizeof track->contact_offset);
  sl_visible_offset_entity=0;
  sl_native_los_budget=48;
  track->rescan=.10f;
  const uint32_t target=sl_choose_target(mod,track->weapon,&track->distance);
  track->last_contact=sl_last_body_contact_entity;
  sl_copy(track->contact_offset,sl_last_body_contact_offset,sizeof track->contact_offset);
  if(target!=track->target){
   track->target=target;
   track->progress=0.f;
  }
  for(unsigned i=0;i<3;i++)track->visible_offset[i]=sl_visible_offset_entity==target?sl_visible_target_offset[i]:0.f;
 }
 if(!track->target || !sl_valid_target(mod,track->target,point)){
  track->target=0;track->progress=0.f;track->state=1;return;
 }
 for(unsigned i=0;i<3;i++)track->point[i]=point[i]+track->visible_offset[i];
 track->progress+=dt/sl_config_acquire_s;
 if(track->progress>=1.f){track->progress=1.f;track->state=3;}
 else track->state=2;
}

static void sl_tick(HfMod *mod,float dt){
 const HfApi *api=HF_API(mod);
 if(dt<0)dt=0;if(dt>0.1f)dt=0.1f;sl_age+=dt;sl_fallback_arm_scan-=dt;
 if(!sl_game){size_t bytes=0;sl_game=api->module_base("game.dll",&bytes);if(!sl_game||bytes<0x347D000){sl_game=0;return;}
  sl_exe=api->module_base("helldivers2.exe",&bytes);if(!sl_exe){sl_game=0;return;}}
 if(!sl_position){sl_position=hf_fn_UnitNodeWorldPosition(mod);if(!sl_position)return;}
 /* Goliath's Havok closest-hit implementation has these verified
  * signatures for build 25480438; never call the native address on mismatch.
  * Keep the state unverified if an older/changed EXE is loaded. */
 if(!sl_native_los_ready&&api->code_matches&&
    api->code_matches(sl_exe+0x7F4590,"48 8B C4 F3 0F 11 58 20 89 48 08 55 53 56 57 41 54 41 55 41 56 41 57")&&
    api->code_matches(sl_exe+0x79F860,"33 C0 4C 8D 05 C7 B2 01 02")){
  sl_native_los_ready=1;
  api->log(mod,"BALLISTA LOS: Havok closest-hit ABI signatures verified; automatic terrain blocking ACTIVE [weapon root -> target]");
 }
 sl_track_missile_motion(mod);
 sl_menu_blocked=sl_menu_is_open(mod);
 /* v0.5.3: independent bounded climb pulse for every tracked T missile; no SetGuidanceTarget or SetVelocity. */
 if(!sl_native && api->code_matches &&
  api->code_matches(sl_game+0x645D90,"41 56 48 83 EC 20 3B 15 84 DE E3 02 45 0F B6 F0 4C 8B D1")&&
  api->code_matches(sl_game+0xFDDF80,"48 89 6C 24 18 56 41 56 41 57 48 83 EC 30 80 B9 1D 30 00 00 00 4D 8B F1")){
  sl_native=1;api->log(mod,"EXOLAB SPEARHEAD LOCK: native seeking mode2 and replication pins verified");
 }
 if(!sl_hook && api->hook_ex && api->code_matches &&
  api->code_matches(sl_game+0x6128B0,"48 8B C4 48 89 58 10 55 56 57 41 54 41 55 41 56 41 57 48 8D A8 18 FB FF FF")){
  sl_release_fire_supported=api->code_matches(sl_game+0x6174C2,"89 7C 24 28 C7 44 24 20 FF FF FF FF E8 DD B3 FF FF");
  if(sl_release_fire_supported && !hf_hook_ProjectileFire(mod,sl_native_fire,&sl_original_fire,85)){
   sl_hook=1;api->log(mod,"EXOLAB SPEARHEAD LOCK: scoped fire gate installed; only locked clone affected");
  }
 }
 if(sl_hook && sl_release_fire_supported && !sl_trigger_hook_attempted){
  sl_trigger_hook_attempted=1;
  if(hf_hook_WeaponApplyReplicatedTrigger(mod,sl_replicated_trigger,&sl_replicated_trigger_next,0))
   api->log(mod,"BALLISTA: observer trigger filter unavailable");
  else api->log(mod,"BALLISTA: observer trigger filter installed");
 }
 if(sl_ready&&(!sl_loft_registered||!sl_right_registered||(sl_swarm_ready&~sl_swarm_registered))){
  if(sl_reg_retry>0.f)sl_reg_retry-=dt;
  else {
   sl_reg_retry=2.f;
   void *dll=GetModuleHandleA("mechlab.dll");
   MlGetArsenal get=dll?(MlGetArsenal)GetProcAddress(dll,"mechlab_get_arsenal_api"):NULL;
   const MlArsenalApi *arsenal=get?get(ML_ARSENAL_ABI):NULL;
   if(arsenal&&arsenal->abi==ML_ARSENAL_ABI&&
      arsenal->size>=offsetof(MlArsenalApi,supports_position)+sizeof(arsenal->supports_position)&&
      arsenal->register_external&&arsenal->resolve&&arsenal->supports_position){
    const char *ids[2]={SL_LOFT_EQUIP,SL_RIGHT_EQUIP};
    const uint64_t resources[2]={sl_loft_arm,sl_right_arm};
    const uint32_t positions[2]={ML_W_POSITION_LEFT,ML_W_POSITION_RIGHT};
    for(unsigned slot=0;slot<2;slot++){
     int *registered=slot?&sl_right_registered:&sl_loft_registered;
     MlExternalWeaponRegistration spec={0};spec.size=sizeof spec;
     spec.equipment_id=ids[slot];spec.entity=resources[slot];spec.donor_entity=PATRIOT_ROCKET;
     spec.position_mask=positions[slot];spec.feed_kind=ML_W_FEED_MAGAZINE;
     if(!*registered && resources[slot] && arsenal->register_external(mod,&spec)&&arsenal->resolve(ids[slot])==resources[slot]&&
        arsenal->supports_position(ids[slot],positions[slot])){
      exolab_arm_problem(ids[slot],NULL);
      *registered=1;
      api->log(mod,"BALLISTA: %s LAUNCHER REGISTERED %s arm=%016llx missile=%016llx",
       slot?"RIGHT":"LEFT",ids[slot],(unsigned long long)resources[slot],(unsigned long long)sl_missiles[slot]);
     }
     if(!*registered && resources[slot])exolab_arm_problem(ids[slot],"Ballista registration failed. Check the Patriot magazine and equipment ID.");
     if(!(sl_swarm_ready&(1u<<slot)) || (sl_swarm_registered&(1u<<slot)))continue;
     const char *id=slot?SL_SWARM_RIGHT:SL_SWARM_LEFT;
     MlExternalWeaponRegistration swarm={.size=sizeof swarm,.equipment_id=id,.entity=sl_swarm_arms[slot],
      .donor_entity=PATRIOT_ROCKET,.position_mask=positions[slot],.feed_kind=ML_W_FEED_MAGAZINE};
     if(arsenal->register_external(mod,&swarm) && arsenal->resolve(id)==swarm.entity &&
        arsenal->supports_position(id,positions[slot])){
      exolab_arm_problem(id,NULL);
      sl_swarm_registered|=1u<<slot;
      api->log(mod,"EXOLAB SWARM: registered %s launcher entity=%016llx",slot?"right":"left",(unsigned long long)swarm.entity);
     }else exolab_arm_problem(id,"Swarm registration failed. Check the private magazine and equipment ID.");
    }
   }
  }
 }
 for(unsigned side=0;side<4;side++){
  SlPendingLaunch *launch=&sl_pending_launches[side];
  if(launch->missile)sl_bind_missile(mod,launch);
  if(launch->target && sl_age-launch->launched_at>.7f){
   if(sl_missile_logs++<15)api->log(mod,"EXOLAB SPEARHEAD LOCK: missile binding timed out arm=%u target=%u",launch->weapon,launch->target);
   *launch=(SlPendingLaunch){0};
   if(side>=2)sl_swarm_cancel(side-2);
  }
 }
 uint32_t parent=0;
 const int piloting=sl_hook && sl_ready && sl_native && sl_find_piloted_arm(mod,&parent);
 if(piloting){
  sl_suit_unit=parent;
  sl_uplink_sync(mod,sl_suit_entity,parent);
 }else{
  sl_suit_unit=0;
  sl_uplink_set(mod,0);
 }
 const int interactive=piloting && !sl_menu_blocked && sl_input_focused();
 for(int side=0;side<2;side++){
  int swarm=0;
  const uint32_t weapon=piloting?sl_guided_in_slot(mod,sl_suit_entity,side,&swarm):0;
  SlArmTrack *track=&sl_arm_tracks[side];
  if(track->weapon!=weapon){
   track->weapon=weapon;
   sl_ammo_poll[side]=0.f;
   sl_reset_track(track);
   sl_swarm_cancel((unsigned)side);
   if(weapon)track->rescan=.05f*side;
  }
  if(!weapon || !interactive){sl_reset_track(track);sl_swarm_cancel((unsigned)side);continue;}
  if(swarm)sl_swarm_tick_arm(mod,track,(unsigned)side,dt);
  else sl_tick_arm(mod,track,side,dt);
 }
 sl_publish_hud(mod,interactive);
 if(sl_screen && interactive!=sl_screen_shown){
  api->screen_show(mod,sl_screen,interactive);
  sl_screen_shown=interactive;
 }
}
/* Restore the donor-visual residency requests that v0.5.3 used and
 * v0.5.4 accidentally omitted during consolidation. The stock FAF-14 Spear's
 * visual/Unit dependencies may otherwise be absent on some missions, causing
 * a purple missing-asset placeholder despite working seeker behavior.
 * Use the donor records' own package IDs, not guessed resource hashes.
 * SDK 18 load_package holds accepted packages for the current session;
 * LOADING is expected initially and is not a failure. */
static void sl_retain_visual_package(HfMod *mod,uint64_t resource,const char *label){
 const HfApi *api=HF_API(mod);
 const HfLoadoutPackage *p=hf_record(mod,resource,HfLoadoutPackage);
 if(!p||!p->package){
  api->log(mod,"EXOLAB SPEARHEAD VISUAL: %s package not readable; visual residency unverified",label);
  return;
 }
 if(!api->load_package){
  api->log(mod,"EXOLAB SPEARHEAD VISUAL: SDK load_package missing for %s",label);
  return;
 }
 int status=api->load_package(mod,p->package);
 api->log(mod,"EXOLAB SPEARHEAD VISUAL: %s donor_package=%016llx status=%d (%s)",
  label,(unsigned long long)p->package,status,
  status==HF_PACKAGE_RESIDENT?"RESIDENT":
  status==HF_PACKAGE_LOADING?"LOADING":"FAILED");
}
void exolab_ballista_warm_donors(HfMod *mod){
 sl_retain_visual_package(mod,PATRIOT_ROCKET,"Patriot launcher / Ballista donor");
 sl_retain_visual_package(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,"Patriot chassis");
 sl_retain_visual_package(mod,SPEAR_ENTITY,"FAF-14 Spear / missile visual");
 sl_retain_visual_package(mod,HF_ENTITY_STAX3_W_A_S_P_LAUNCHER,"StA-X3 Wasp / missile visual");
}

static void sl_pair_problem(int swarm,const char *why){
 exolab_arm_problem(swarm?SL_SWARM_LEFT:SL_LOFT_EQUIP,why);
 exolab_arm_problem(swarm?SL_SWARM_RIGHT:SL_RIGHT_EQUIP,why);
}
static void sl_swarm_configure(HfMod *mod){
 if(!sl_spawn_listener){sl_pair_problem(1,"Missile spawn listener unavailable. Check HellForge hooks.");return;}
 if(sl_swarm_ready==3u)return;
 const HfApi *api=HF_API(mod);
 const HfProjectileWeapon *wasp=hf_record(mod,HF_ENTITY_STAX3_W_A_S_P_LAUNCHER,HfProjectileWeapon);
 const HfProjectileWeapon *patriot=hf_record(mod,PATRIOT_ROCKET,HfProjectileWeapon);
 const HfWeaponMagazine *patriot_mag=hf_record(mod,PATRIOT_ROCKET,HfWeaponMagazine);
 const HfWeaponData *patriot_data=hf_record(mod,PATRIOT_ROCKET,HfWeaponData);
 const HfFn_ProjectileInfoOf projectile_info=hf_fn_ProjectileInfoOf(mod);
 const HfProjectileSettings *settings=wasp && projectile_info?projectile_info(wasp->projectile):NULL;
 if(!wasp || !patriot || !patriot_mag || !patriot_data || !settings ||
    settings->type!=wasp->projectile || settings->damage!=HF_DAMAGE_STAX3_W_A_S_P_LAUNCHER_AND_1_OTHER ||
    settings->pellet_count!=1){
  sl_pair_problem(1,"Wasp shot or Patriot launcher records invalid. Check projectile and pellet edits.");
  api->log(mod,"EXOLAB SWARM: Wasp projectile record unavailable or unexpected type=%u",wasp?wasp->projectile:0);
  return;
 }
 unsigned donor_index=SL_SWARM_DONORS;
 for(unsigned i=0;i<SL_SWARM_DONORS;i++){
  if(wasp->projectile_entity){
   if(wasp->projectile_entity==sl_swarm_donors[i]){donor_index=i;break;}
  }else{
   const HfUnit *unit=hf_record(mod,sl_swarm_donors[i],HfUnit);
   if(unit && unit->unit==SL_WASP_UNIT){donor_index=i;break;}
  }
 }
 const HfSeekingMissile *donor=donor_index<SL_SWARM_DONORS?
  hf_record(mod,sl_swarm_donors[donor_index],HfSeekingMissile):NULL;
 if(!donor){
  sl_pair_problem(1,"Wasp seeker does not match the supported donor. Check Wasp missile edits.");
  api->log(mod,"EXOLAB SWARM: verified Wasp seeker unavailable stock_entity=%016llx",
   (unsigned long long)wasp->projectile_entity);
  return;
 }
 for(unsigned side=0;side<2;side++){
  sl_missiles[2+side]=sl_swarm_missile_clones[donor_index][side];
  if((sl_swarm_ready&(1u<<side)) || !sl_swarm_arms[side] || !sl_missiles[2+side])continue;
  HfProjectileWeapon *pw=hf_record(mod,sl_swarm_arms[side],HfProjectileWeapon);
  HfWeaponMagazine *mag=hf_record(mod,sl_swarm_arms[side],HfWeaponMagazine);
  HfWeaponData *data=hf_record(mod,sl_swarm_arms[side],HfWeaponData);
  HfSeekingMissile *seek=hf_record(mod,sl_missiles[2+side],HfSeekingMissile);
  if(!pw || !mag || !data || !seek || pw==patriot || mag==patriot_mag || data==patriot_data || seek==donor){
   exolab_arm_problem(side?SL_SWARM_RIGHT:SL_SWARM_LEFT,!seek || seek==donor?
    "Private Wasp seeker unavailable. Check missile mods and component 196.":
    "Private Patriot launcher records missing or shared.");
   api->log(mod,"EXOLAB SWARM: %s launcher private components unavailable",side?"right":"left");
   continue;
  }
  const uint32_t entity_seek_mode=2;
  sl_copy(seek,&entity_seek_mode,sizeof entity_seek_mode);
  pw->projectile=wasp->projectile;
  pw->projectile_entity=sl_missiles[2+side];
  pw->infinite_ammo=0;
  pw->speed_multiplier=wasp->speed_multiplier;
  pw->weapon_function_projectile_type=wasp->projectile;
  mag->first_projectile=wasp->projectile;
  for(unsigned i=0;i<sizeof mag->pattern/sizeof mag->pattern[0];i++)
   if(mag->pattern[i])mag->pattern[i]=wasp->projectile;
  mag->capacity=SL_SWARM_CAPACITY;
  mag->max_magazines=mag->starting_magazines=mag->magazines_from_supply=0;
  data->crosshair_type=side?0u:16u;
  sl_swarm_ready|=1u<<side;
  api->log(mod,"EXOLAB SWARM: %s donor verified projectile=%u magazine=%u seeker=%016llx",
   side?"right":"left",pw->projectile,mag->capacity,(unsigned long long)sl_missiles[2+side]);
 }
}

static void sl_entities_ready(HfMod *mod){
 /* User-supplied symmetrical launcher patch replaces the Patriot visual donor;
  * both owned arm clones reuse its resource data, without inverting the mesh. */
 sl_type_count=0;sl_type_reported=0;
 sl_ready=sl_loft_registered=sl_right_registered=0;
 sl_swarm_ready=sl_swarm_registered=0;sl_reg_retry=0.f;
 sl_pair_problem(0,"Ballista is waiting for the Patriot and Spear records.");
 sl_pair_problem(1,"Swarm is waiting for launcher and seeker verification.");
 const HfProjectileWeapon *donor=hf_record(mod,PATRIOT_ROCKET,HfProjectileWeapon);
 const HfWeaponMagazine *donor_mag=hf_record(mod,PATRIOT_ROCKET,HfWeaponMagazine);
 const HfWeaponData *donor_data=hf_record(mod,PATRIOT_ROCKET,HfWeaponData);
 const HfSeekingMissile *stock_seek=hf_record(mod,SL_SPEAR_MISSILE,HfSeekingMissile);
 if(!donor||!donor_mag||!donor_data||!stock_seek){
  sl_pair_problem(0,"Patriot launcher or Spear missile donor missing.");
  HF_API(mod)->log(mod,"BALLISTA: REFUSED missing donor or private missile record");return;
 }
 const uint64_t arms[2]={sl_loft_arm,sl_right_arm};
 HfSeekingMissile *seek[2]={hf_record(mod,sl_missiles[0],HfSeekingMissile),hf_record(mod,sl_missiles[1],HfSeekingMissile)};
 if(!seek[0] || !seek[1] || seek[0]==seek[1] || seek[0]==stock_seek || seek[1]==stock_seek){
  sl_pair_problem(0,"Private Spear seeker missing or shared. Check missile mods and component 196.");return;
 }
 uint32_t guidance_mode=2u;
 for(unsigned slot=0;slot<2;slot++){
  sl_copy(seek[slot],&guidance_mode,4);
  HfProjectileWeapon *pw=hf_record(mod,arms[slot],HfProjectileWeapon);
  HfWeaponMagazine *mag=hf_record(mod,arms[slot],HfWeaponMagazine);
  HfWeaponData *data=hf_record(mod,arms[slot],HfWeaponData);
  if(!pw||!mag||!data||pw==donor||mag==donor_mag||data==donor_data){
   sl_pair_problem(0,"Patriot launcher firing, handling or magazine record missing or shared.");
   HF_API(mod)->log(mod,"BALLISTA: REFUSED %s launcher; missing or shared donor components",
    slot?"RIGHT":"LEFT");return;
  }
  pw->projectile=SPEAR_TYPE;pw->projectile_entity=sl_missiles[slot];
  mag->first_projectile=SPEAR_TYPE;
  if(mag->magazine_type==1u)for(unsigned i=0;i<32;i++)if(mag->pattern[i])mag->pattern[i]=SPEAR_TYPE;
  /* Experiment: do not give this guided launcher the donor's hardcoded
   * native aiming reticle. Guidance Track supplies the targeting graphics;
   * the right clone only uses the zero crosshair type, retaining the
   * proven left-arm value 16. Both clones remain private: the original
   * vanilla Patriot record and global reticle are untouched.
   * Crosshair ID zero is unverified in SDK18, so test native reticle behavior
   * during ammo depletion and return to a vanilla mech before promoting. */
  data->crosshair_type=slot ? 0u : 16u;
  HF_API(mod)->log(mod,"BALLISTA: %s launcher configured resource=%016llx capacity=%u native_crosshair=%u (was=%u)",
   slot?"RIGHT":"LEFT",(unsigned long long)arms[slot],mag->capacity,
   (unsigned)data->crosshair_type,(unsigned)donor_data->crosshair_type);
 }
 sl_ready=1;
 sl_swarm_configure(mod);
 sl_rounds_fn=hf_fn_MagazineRounds(mod);
 sl_spares_fn=hf_fn_OwnSpareAmmo(mod);
 HF_API(mod)->log(mod,"BALLISTA: LEFT missile=%016llx RIGHT missile=%016llx mode=%u magazine_fn=%u spare_fn=%u; proven 30-degree loft UNCHANGED",
  (unsigned long long)sl_missiles[0],(unsigned long long)sl_missiles[1],guidance_mode,
  sl_rounds_fn!=NULL,sl_spares_fn!=NULL);
 if(!sl_rule){
  HfShotRule rule={0};rule.size=sizeof rule;rule.projectile=SPEAR_TYPE;
  sl_source[0]=sl_loft_arm;sl_source[1]=sl_right_arm;sl_source[2]=0;rule.sources=sl_source;
  rule.damage=1.75f;rule.armor_penetration=rule.speed=rule.gravity=rule.drag=1.f;
  rule.flags=HF_SHOT_MULTIPLAYER;
  sl_rule=HF_API(mod)->modify_shots(mod,&rule);
  HF_API(mod)->log(mod,"BALLISTA DAMAGE: two private launchers shot rule=%u; native missile damage still unverified",sl_rule);
 }
}
#include "../core/ml_pilot_audio.h"
#define SL_WAV_LOST_SECONDS 0.23623f
static void sl_stop_ballista(void){
 for(unsigned i=ML_CUE_LOCKING;i<=ML_CUE_LOST;i++)ml_pilot_audio_stop((MlPilotCue)i);
}
static void sl_audio_stop(HfMod *mod){
 /* Call only while Spearhead owns the active audio phase, never every tick. */
 (void)mod;
 if(sl_audio_phase!=SL_AUDIO_SILENT)sl_stop_ballista();
 sl_audio_phase=SL_AUDIO_SILENT;
 sl_audio_phase_elapsed=0.f;
}
static void sl_audio_begin(HfMod *mod,SlAudioPhase phase,const char *wav,int loop,uint32_t target){
 sl_audio_phase=phase;
 sl_audio_phase_elapsed=0.f;
 sl_stop_ballista();
 ml_pilot_audio_start(phase==SL_AUDIO_LOCKED_LOOP?ML_CUE_LOCKED:
    phase==SL_AUDIO_LOCKING_LOOP?ML_CUE_LOCKING:ML_CUE_LOST,loop);
 if(sl_audio_event_logs++<96u)
  HF_API(mod)->log(mod,"EXOLAB SPEARHEAD AUDIO: phase=%s entity=%u file=%s loop=%d",
   phase==SL_AUDIO_TARGET_LOST?"TARGET_LOST":
   phase==SL_AUDIO_LOCKING_LOOP?"TARGET_LOCKING_LOOP":"TARGET_LOCKED_LOOP",
   target,wav,loop);
}
static void sl_audio_for_current_target(HfMod *mod,uint32_t target,int locked){
 if(!target)return;
 if(locked)
  sl_audio_begin(mod,SL_AUDIO_LOCKED_LOOP,"Target_Locked_Loop.wav",1,target);
 else
  sl_audio_begin(mod,SL_AUDIO_LOCKING_LOOP,"Target_Locking_Loop.wav",1,target);
}
static void sl_audio_tick(HfMod *mod,float dt){
 /* No sound when the reticle is hidden, including the Escape menu and empty
  * magazines. Do not play a spurious TARGET_LOST just for closing the menu. */
 if(!sl_screen_shown||sl_menu_blocked||!sl_suit_unit||
    !sl_hook||!sl_ready||!sl_native){
  sl_audio_stop(mod);
  sl_audio_reticle_target=0u;
  return;
 }
 const SlArmTrack *audible=NULL;
 for(unsigned i=0;i<2;i++){
  const SlArmTrack *track=&sl_arm_tracks[i];
  if(!track->target || (track->state!=2 && track->state!=3))continue;
  if(!audible || track->state>audible->state ||
     (track->state==audible->state && track->target==sl_audio_reticle_target))audible=track;
 }
 uint32_t target=audible?audible->target:0;
 int locked=audible && audible->state==3;
 if(target!=sl_audio_reticle_target){
  uint32_t previous=sl_audio_reticle_target;
  sl_audio_reticle_target=target;
  if(previous){
   /* Play one Lost cue for the old target, even on a direct A -> B switch.
    * The new target's loop begins when this short cue finishes. */
   sl_audio_begin(mod,SL_AUDIO_TARGET_LOST,"Target_Lost.wav",0,previous);
  }else if(target){
   /* Immediately begin locking for a newly selected target. A still-playing
    * Lost cue remains the only exception, to avoid chopping it mid-sound. */
   if(sl_audio_phase!=SL_AUDIO_TARGET_LOST)
    sl_audio_for_current_target(mod,target,locked);
  }else if(sl_audio_phase!=SL_AUDIO_TARGET_LOST){
   sl_audio_stop(mod);
  }
 }
 if(sl_audio_phase==SL_AUDIO_TARGET_LOST){
  sl_audio_phase_elapsed+=dt;
  if(sl_audio_phase_elapsed>=SL_WAV_LOST_SECONDS){
   if(target)sl_audio_for_current_target(mod,target,locked);
   else {sl_audio_phase=SL_AUDIO_SILENT;sl_audio_phase_elapsed=0.f;}
  }
 }else if(sl_audio_phase==SL_AUDIO_LOCKING_LOOP&&target&&locked){
  sl_audio_begin(mod,SL_AUDIO_LOCKED_LOOP,"Target_Locked_Loop.wav",1,target);
 }else if(sl_audio_phase==SL_AUDIO_LOCKED_LOOP&&target&&!locked){
  /* A same-target regression to acquiring restarts the locking loop. */
  sl_audio_begin(mod,SL_AUDIO_LOCKING_LOOP,"Target_Locking_Loop.wav",1,target);
 }
}
static void sl_swarm_audio_tick(HfMod *mod){
 const unsigned pending=sl_swarm_cue_pending;
 sl_swarm_cue_pending=0;
 if(!pending || !sl_screen_shown || exolab_game_hud_hidden() ||
    sl_audio_phase!=SL_AUDIO_SILENT || sl_age<sl_swarm_cue_at)return;
 (void)mod;
 ml_pilot_audio_start((sl_swarm_cue_index++&1u)?ML_CUE_SWARM_B:ML_CUE_SWARM_A,0);
 sl_swarm_cue_at=sl_age+.60f;
}
static int sl_init(const HfApi *api,HfMod *mod){
 sl_mod=mod;
 if(!api->build_id || !api->build_id() ||
    api->build_id()[0]!='2'||api->build_id()[1]!='5'||
    api->build_id()[2]!='4'||api->build_id()[3]!='8'||
    api->build_id()[4]!='0'||api->build_id()[5]!='4'||
    api->build_id()[6]!='3'||api->build_id()[7]!='8'||
    api->build_id()[8]!='\0'){
  api->log(mod,"EXOLAB SPEARHEAD LOCK: UNSUPPORTED game build; private native hook disabled; older weapons remain available");
  return 0;
 }
 HfEntity missile={0};missile.size=sizeof missile;
 missile.name=SL_LOFT_MISSILE_RESOURCE;missile.base=SL_SPEAR_MISSILE;
 missile.own_all=1;missile.own_components=sl_owned_missile;
 sl_missiles[0]=api->add_entity(mod,&missile);
 HfEntity arm={0};arm.size=sizeof arm;
 arm.name=SL_LOFT_ARM_RESOURCE;arm.base=PATRIOT_ROCKET;
 arm.unit=SL_LOFT_ARM_RESOURCE; /* private model in this mod's data patch */
 arm.own_all=1;arm.own_components=sl_owned_arm;
 sl_loft_arm=api->add_entity(mod,&arm);
 HfEntity right={0};right.size=sizeof right;
 right.name=SL_RIGHT_ARM_RESOURCE;right.base=PATRIOT_ROCKET;
 right.unit=SL_LOFT_ARM_RESOURCE; /* same symmetric model, no mirroring */
 right.own_all=1;right.own_components=sl_owned_arm;
 sl_right_arm=api->add_entity(mod,&right);
 missile.name="somethinglurks/exolab/ballista/waypoint_right_missile";
 sl_missiles[1]=api->add_entity(mod,&missile);
 if(!sl_loft_arm||!sl_right_arm||!sl_missiles[0]||!sl_missiles[1]||sl_missiles[0]==sl_missiles[1]||sl_loft_arm==sl_right_arm)return 1;
 const char *swarm_units[]={"somethinglurks/exolab/arms/swarm57_left","somethinglurks/exolab/arms/swarm57_right"};
 for(unsigned side=0;side<2;side++){
  HfEntity launcher=arm;
  launcher.name=launcher.unit=swarm_units[side];
  sl_swarm_arms[side]=api->add_entity(mod,&launcher);
 }
 static char swarm_clone_names[SL_SWARM_DONORS][2][52];
 static const char clone_prefix[]="somethinglurks/exolab/swarm57/seeker_";
 for(unsigned i=0;i<SL_SWARM_DONORS;i++)for(unsigned side=0;side<2;side++){
  HfEntity dart=missile;
  char *name=swarm_clone_names[i][side];
  sl_copy(name,clone_prefix,sizeof clone_prefix);
  name[sizeof clone_prefix-1]=(char)('4'+i);
  name[sizeof clone_prefix]=side?'r':'l';
  dart.name=name;
  dart.base=sl_swarm_donors[i];
  sl_swarm_missile_clones[i][side]=api->add_entity(mod,&dart);
 }
 if(api->size>=offsetof(HfApi,screen_show)+sizeof(api->screen_show)&&api->add_screen&&api->screen_show){
  HfScreen screen={0};screen.size=sizeof screen;screen.name="Ballista Guidance Track HUD";screen.key=0;screen.flags=0;screen.draw=sl_draw;
  sl_screen=api->add_screen(mod,&screen);
  if(sl_screen)api->screen_show(mod,sl_screen,0);
 }
 api->log(mod,"BALLISTA: created independent LEFT=%016llx RIGHT=%016llx missiles=%016llx/%016llx; native point guidance DISABLED",
  (unsigned long long)sl_loft_arm,(unsigned long long)sl_right_arm,(unsigned long long)sl_missiles[0],(unsigned long long)sl_missiles[1]);
 return 0;
}
