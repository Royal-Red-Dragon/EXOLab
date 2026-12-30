#ifndef MECHLAB_RUNTIME_API_H
#define MECHLAB_RUNTIME_API_H
#include <stdint.h>
/* Public C ABI v1. Call only from the HellForge GAME THREAD; NEVER render callbacks.
 * Frames still control actual animations, velocity, weapons, and explosions.
 * The core owns resource values and computes modifiers; adapters consume snapshots. */
#define ML_RUNTIME_ABI 2u
#define ML_MAX_MODIFIERS 16u
#define ML_FWD 1u
#define ML_BACK 2u
#define ML_LEFT 4u
#define ML_RIGHT 8u
#define ML_INPUT_SPRINT 16u
#define ML_INPUT_JETS_BURNING 32u
#define ML_INPUT_JETS_ACTIVE 64u /* Airborne: pauses fuel regeneration, without implying actual thrust. */
#define ML_FEATURE_SPRINT 1u
#define ML_FEATURE_JETS 2u
#define ML_FEATURE_RESERVES_HUD 4u /* allow shared reserves/utility HUD in the ship test yard */
#define ML_MOD_OMNI_SPRINT 1u
#define ML_FLAG_OVERHEAT 1u
#define ML_FLAG_SPRINTING 2u
#define ML_FLAG_JETS_BURNING 4u
#define ML_FLAG_OMNI_SPRINT 8u
#define ML_FLAG_OVERHEAT_OVERRIDE 16u
#define ML_FLAG_SPRINT_FUEL 32u

typedef struct MlFrameSpec {
    uint32_t size;
    float max_heat, max_fuel;
    float sprint_heat_per_sec, cooling_per_sec, cooling_delay;
    float fuel_regen_per_sec, fuel_regen_delay, jets_fuel_per_sec;
    float sprint_speed_scale;
    float heat_restart_fraction;
    uint32_t features;
} MlFrameSpec;
typedef struct MlModifier {
    uint32_t size;
    float cooling_mul;          /* 1 normal, >1 improved */
    float heat_generation_mul;  /* 1 normal, <1 reduced */
    float fuel_regen_mul;
    float fuel_use_mul;
    float sprint_speed_mul;
    float heat_capacity_add;
    float fuel_capacity_add;
    float walk_speed_mul; /* ABI 2: walking speed independent from sprint speed */
    uint32_t flags;             /* ML_MOD_* */
} MlModifier;
typedef struct MlSnapshot {
    uint32_t size, entity, unit, flags, features;
    float heat, max_heat, fuel, max_fuel;
    float cooling_per_sec, heat_generation_mul;
    float fuel_regen_per_sec, fuel_use_mul;
    float sprint_speed_mul;
    float walk_speed_mul; /* ABI 2 */
} MlSnapshot;
typedef struct MlVentResult {
    uint32_t size;
    float removed_heat, removed_fuel;
} MlVentResult;
typedef struct MlRuntimeApi {
    uint32_t size, abi;
    /* Bind or refresh one unique spawned machine. Use both entity and unit
       handles to disambiguate reused ids. Returns 1 on success. */
    int (*bind)(uint32_t entity, uint32_t unit, const MlFrameSpec *spec);
    void (*unbind)(uint32_t entity, uint32_t unit);
    /* A frame reports inputs each game tick. Engine writes to motion remain
       the frame adapter's responsibility. */
    int (*set_inputs)(uint32_t entity, uint32_t unit, uint32_t input_flags);
    /* Modifier ID belongs to an installed equipment/ability source. Reapplying
       same ID replaces it, never stacks it a second time. Pass NULL to remove. */
    int (*set_modifier)(uint32_t entity, uint32_t unit, uint64_t source_id, const MlModifier *modifier);
    int (*get_snapshot)(uint32_t entity, uint32_t unit, MlSnapshot *out);
    /* Positive heat adds heat, negative removes it; positive fuel restores
       fuel, negative spends it. Returns 0 on invalid/insufficient fuel. */
    int (*adjust)(uint32_t entity, uint32_t unit, float heat_delta, float fuel_delta);
    /* Apply effective generation/use multipliers (e.g. laser shots, fueled
       equipment). Raw adjust() bypasses those multipliers for scripted refunds. */
    int (*generate_heat)(uint32_t entity, uint32_t unit, float base_heat);
    int (*spend_fuel)(uint32_t entity, uint32_t unit, float base_fuel);
    /* Resource-only part of a vent. Caller implements radial effects and damage.
       Passing 0 for either fraction leaves that resource untouched. */
    int (*vent)(uint32_t entity, uint32_t unit, float heat_fraction, float fuel_fraction, MlVentResult *out);
    /* Only call for the locally piloted machine: opts into the framework HUD. */
    void (*local_pilot)(uint32_t entity, uint32_t unit);
} MlRuntimeApi;

#if defined(_WIN32) || defined(__MINGW32__) || defined(_MSC_VER)
#define ML_EXPORT __declspec(dllexport)
#else
#define ML_EXPORT
#endif
ML_EXPORT const MlRuntimeApi *mechlab_get_api(uint32_t requested_abi);
/* Read-only active SAVED profile lookup; v1. The framework owns selection.
 * Returns 1 if the active saved profile is for frame_id and has the named slot;
 * out_item receives the equipment ID or an empty string for stock/empty.
 * Returns 0 on mismatch/unavailable and always clears the output buffer. */
#define ML_LOADOUT_ABI 1u
typedef struct MlLoadoutApi {
    uint32_t size, abi;
    int (*get_item)(const char*frame_id, const char*slot_id, char*out_item, uint32_t out_capacity);
} MlLoadoutApi;
ML_EXPORT const MlLoadoutApi *mechlab_get_loadout_api(uint32_t requested_abi);
/* Reactor configuration ABI v1. Frames own their actual movement, weapons
 * and abilities; core supplies only numeric heat/fuel operating parameters.
 * Unknown reactor IDs fail closed, allowing a Standard fallback. */
#define ML_REACTOR_ABI 1u
typedef struct MlReactorValues {
 uint32_t size;
 float heat_capacity,heat_dissipation,heat_cooling_delay;
 float fuel_capacity,fuel_recharge,fuel_recharge_delay;
 float restart_fraction;
} MlReactorValues;
typedef struct MlReactorApi {
 uint32_t size,abi;
 int (*resolve)(const char*id,MlReactorValues*out);
} MlReactorApi;
ML_EXPORT const MlReactorApi*mechlab_get_reactor_api(uint32_t requested_abi);
/* Optional energy-weapon integration. Game thread only. Read power before
 * charging. Commit heat once per accepted shot; a return of 0 denies firing.
 * Providers apply these factors to their own weapon data. */
#define ML_ENERGY_ABI 1u
typedef struct MlEnergyPower {
 uint32_t size;
 float damage_multiplier,charge_time_multiplier;
 int can_fire;
} MlEnergyPower;
typedef struct MlEnergyApi {
 uint32_t size,abi;
 int (*get_power)(uint32_t entity,uint32_t unit,MlEnergyPower *out);
 int (*commit_shot)(uint32_t entity,uint32_t unit,float heat);
} MlEnergyApi;
ML_EXPORT const MlEnergyApi *mechlab_get_energy_api(uint32_t abi);
/* Internal (only the core DLL calls this once per game frame). */
void ml_runtime_tick(float dt);
void ml_runtime_reset(void);
void ml_runtime_hud(MlSnapshot *out);
void ml_runtime_plasma_fuel_lock(uint32_t entity,uint32_t unit,int locked);
#endif
