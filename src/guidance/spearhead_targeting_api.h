#ifndef SPEARHEAD_TARGETING_API_H
#define SPEARHEAD_TARGETING_API_H
#include <stdint.h>
/* MLS/FAF-7 Ballista SDK18 runtime integration (Windows x64).
 * Look these functions up with GetProcAddress(GetModuleHandleA("mechlab.dll"),
 * "spearhead_set_targeting") and "spearhead_set_los_provider".
 * Call from the game thread. The provider pointer is not retained across DLL
 * unload; unregister it (NULL,NULL) before unloading the provider.
 * Defaults: range 350m, acquisition 1.40s, occlusion bypass OFF.
 * A NULL provider enables guarded native Havok terrain LOS when signatures match game build 25480438; otherwise it safely FAILS OPEN and logs the reason. An explicitly registered external provider overrides the native query.
 */
/* Equipment ID is the stable key for this launcher. This DLL owns the two Ballista IDs above. The per-equipment Dead Zone
 * and targeting profiles are independently configurable on each side.
 * Other unknown IDs return 0. Range and lock time now support independent
 * per-weapon overrides. The legacy global API changes defaults and unmodified
 * weapons; explicitly overridden arms keep their values. */
/* Keep the old left equipment ID for loadout compatibility. */
#define SPEARHEAD_EQUIP_ID "somethinglurks.weapon.spearhead-loft-left"
#define BALLISTA_LEFT_EQUIP_ID SPEARHEAD_EQUIP_ID
#define BALLISTA_RIGHT_EQUIP_ID "somethinglurks.weapon.ballista-right"
#define SPEARHEAD_DEFAULT_DEAD_ZONE_M 65.0f
#define SPEARHEAD_DEFAULT_ACQUIRE_S 1.40f
#define SPEARHEAD_TARGET_NO_OCCLUSION 1u
/* SDK-independent target classification: tested against enemy type armor and
 * baseline hit points. Class cutoff is provisional and can be tuned later.
 * HEAVY: heavy only (Spearhead default); ELITE: medium+heavy; CHAFF: medium+light.
 * This is per equipment ID; this DLL supports both Ballista arms until other
 * guided weapons explicitly register with the shared controller. */
#define SPEARHEAD_PROFILE_HEAVY 1u
#define SPEARHEAD_PROFILE_ELITE 2u
#define SPEARHEAD_PROFILE_CHAFF 3u
typedef int (*SpearheadSetWeaponProfile)(const char *equipment_id,uint32_t profile);
typedef int (*SpearheadGetWeaponProfile)(const char *equipment_id,uint32_t *profile);
/* On a verified game-thread world raycast: 1 unobstructed, 0 blocked,
 * -1 unknown. Do not conflate proximity-perception with terrain LOS. */
typedef int (*SpearheadLOS)(const float from[3],const float target[3],uint32_t target_entity,void *user);
typedef int (*SpearheadSetTargeting)(float max_range_m,float acquire_s,uint32_t flags);
typedef int (*SpearheadSetLOS)(SpearheadLOS raycast,void *user);
typedef int (*SpearheadGetTargeting)(float *range_m,float *acquire_s,uint32_t *flags);
/* LOS development-only test AABB: world-space coordinates in metres.
 * Both pointers NULL => remove the box. Does not obtain terrain geometry.
 * Native Havok LOS is used automatically on the supported game build.
 * This optional test box is an additional, synthetic obstruction. Sensor bypass
 * bit also bypasses this test geometry. Call on the game thread. */
typedef int (*SpearheadSetLOSTestBox)(const float minimum[3],const float maximum[3]);
/* Resolve "spearhead_set_weapon_dead_zone" / "spearhead_get_weapon_dead_zone".
 * Range: 0..800m; 0 disables the warning. These only affect the HUD, not
 * seeker behavior, target selection, or minimum firing range. Game thread. */
typedef int (*SpearheadSetWeaponDeadZone)(const char *equipment_id,float metres);
typedef int (*SpearheadGetWeaponDeadZone)(const char *equipment_id,float *metres);
/* GetProcAddress names: "spearhead_set_weapon_target_profile" and
 * "spearhead_get_weapon_target_profile". Call on the game thread.
 * Changes reset the active lock, to avoid firing at an ineligible target.
 * On-kill telemetry is diagnostic only: no kill is claimed from proximity
 * or launch timing; the SDK's HfKillEvent dealer is logged for comparison. */
/* Configurable per-arm acquisition and detection range. All calls are
 * game-thread-only and keyed to one of the two Ballista equipment IDs.
 * Accepted range 20..800m; acquisition time 0.05..10s.
 * Reset removes an arm's override so it inherits the global defaults. */
typedef int (*SpearheadSetWeaponTargeting)(const char *,float,float);
typedef int (*SpearheadGetWeaponTargeting)(const char *,float *,float *);
typedef int (*SpearheadResetWeaponTargeting)(const char *);
/* Dedicated global sensor switch used by chassis-wide Advanced Sensor mods;
 * per-arm bypass still exists independently. Off on unequip is required. */
typedef int (*SpearheadSetSensorOverride)(int enabled);
typedef int (*SpearheadGetSensorOverride)(int *enabled);
/* Equipment-scoped sensor override. Set 1 for an advanced sensor Passive,
 * 0 on unequip. Global NO_OCCLUSION remains a full-system override. Changing
 * the active weapon's policy resets its target lock for safety. */
typedef int (*SpearheadSetWeaponLOSBypass)(const char *equipment_id,int enabled);
typedef int (*SpearheadGetWeaponLOSBypass)(const char *equipment_id,int *enabled);
/* Export spearhead_set_diagnostics(1) to enable verbose LOS probes,
 * body samples, scan failures and per-missile trace,
 * orientation, raw seeking rows and every climb step. Defaults OFF; all
 * spawn, handoff, abort, summary and kill evidence logs remain enabled. */
typedef int (*SpearheadSetDiagnostics)(int enabled);
/* Native upper-body visibility probes: after root LOS fails, bounded rays
 * sample higher points (up to 18 m from root) and only accept actual Havok
 * hits on the target unit. This approximates partial visibility, not exact
 * renderer mesh coverage or individual exposed pixels. All known collision
 * signatures, fail-safe behavior, native missile guidance and launch control
 * are inherited from v0.6.4. */
#endif
