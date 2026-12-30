#ifndef ML_ARSENAL_API_H
#define ML_ARSENAL_API_H
#include <stdint.h>
/* EXOLab arsenal ABI 1. Original reader fields remain at their original offsets.
 * Added fields are optional, guarded by `size`. All functions game-thread only.
 * A zero resolve result means NOT READY; no engine records may be guessed. */
#define ML_ARSENAL_ABI 1u
#define ML_W_PATRIOT_ROCKET_L   "somethinglurks.weapon.patriot-rocket-left"
#define ML_W_PATRIOT_GATLING_R  "somethinglurks.weapon.patriot-gatling-right"
#define ML_W_EMANCIPATOR_AC_L  "somethinglurks.weapon.emancipator-autocannon-left"
#define ML_W_EMANCIPATOR_AC_R  "somethinglurks.weapon.emancipator-autocannon-right"
#define ML_W_COMPATRIOT_GAT_L  "somethinglurks.weapon.compatriot-gatling-left"
#define ML_W_COMPATRIOT_GAT_R  "somethinglurks.weapon.compatriot-gatling-right"
#define ML_W_LUMBERER_FLAMER_L  "somethinglurks.weapon.lumberer-flamethrower-left"
#define ML_W_LUMBERER_CANNON_R  "somethinglurks.weapon.lumberer-cannon-right"
#define ML_W_BREAKTHROUGH_SHIELD_L "somethinglurks.weapon.breakthrough-shield-left"
#define ML_W_BREAKTHROUGH_FLAK_R "somethinglurks.weapon.breakthrough-flak-right"
#define ML_W_PATRIOT_GATLING_L "somethinglurks.weapon.patriot-gatling-left"
#define ML_W_PATRIOT_ROCKET_R "somethinglurks.weapon.patriot-rocket-right"
#define ML_W_LUMBERER_CANNON_L "somethinglurks.weapon.lumberer-cannon-left"
#define ML_W_LUMBERER_FLAMER_R "somethinglurks.weapon.lumberer-flamethrower-right"
#define ML_W_BREAKTHROUGH_FLAK_L "somethinglurks.weapon.breakthrough-flak-left"
#define ML_W_BREAKTHROUGH_SHIELD_R "somethinglurks.weapon.breakthrough-shield-right"
#define ML_W_POSITION_LEFT 1u
#define ML_W_POSITION_RIGHT 2u
#define ML_W_FEED_MAGAZINE 1u
#define ML_W_FEED_ROUNDS 2u
#define ML_W_FEED_DEFENSIVE 3u
/* Caller must already have registered a private engine entity and must leave
 * its owning HellForge mod enabled. The manifest must declare exactly this ID,
 * kind=weapon, and the requested position(s). No borrowed vanilla entities.
 * Registration is retried from the game thread AFTER ENTITIES_READY and after
 * EXOLab has scanned manifests at GAME_LOADED. Re-registering the SAME ID and
 * entity is idempotent and revalidates reloaded component records. */
typedef struct MlExternalWeaponRegistration {
 uint32_t size;
 const char* equipment_id;
 uint64_t entity;
 uint64_t donor_entity;
 uint32_t position_mask;
 uint32_t feed_kind; /* ML_W_FEED_*; checks private record vs donor */
} MlExternalWeaponRegistration;
struct HfMod; /* SDK handle supplied by the owning weapon add-on */
typedef struct MlArsenalApi {
 uint32_t size, abi;
 /* ABI 1 ORIGINAL FIELDS (do not reorder). */
 uint64_t (*resolve)(const char* equipment_id);
 uint32_t (*magazine_capacity)(const char* equipment_id);
 /* ABI 1 additive extension: check api->size before using these. */
 int (*register_external)(struct HfMod* owner_mod, const MlExternalWeaponRegistration* spec);
 int (*supports_position)(const char* equipment_id, uint32_t position_mask);
} MlArsenalApi;
#endif
