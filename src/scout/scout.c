/* EXO-45S Scout Frame v0.6.1g SDK17 â€” native per-unit mobility prototype (no positional writes).
 * Started from the user-confirmed working v0.3.7 chassis and HD2SDK patch.
 * Applies only SDK-mapped Health and Rotation fields. No unknown vehicle
 * speed offsets, movement hooks, damage-state edits, or animation rewrites.
 */
#include "hellforge_mod.h"
#include <stdint.h>
#include "../core/ml_bindings_api.h"

#define SCOUT_UNIT_ID UINT64_C(0xD2C219A2D6170C15)
#define BASE_GATLING UINT64_C(0x08F6089289C83D22)

static HfRef g_chassis = 0;
#include "../frames/player_chassis.h"
unsigned exolab_scout_registration(void){return frame_registration_state();}
const char *exolab_scout_registration_issue(unsigned slot,uint64_t *resource){
 return frame_registration_issue(slot,resource);
}
HfRef exolab_scout_variant(unsigned slot){
 const unsigned state=frame_registration_state();
 return slot<EXOLAB_SQUAD_SIZE && (!(state&0x100u) || (state&(1u<<slot)))?frame_chassis[slot]:0;
}
static uint64_t g_payload[2] = {0, 0};
HF_MOD_EXPORT uint64_t exolab_scout_chassis(void){return g_chassis;}
#include "motion_probe.h"
#include "../frames/sprint_bridge.h"
#include "mechlab_scout_adapter.h"
#include "../frames/nightly_registry.h"
#include "native_mobility.h"
#include "stock_jet_audio.h"
#include "jump_jet.h"
#include "scout_visuals.h"
#include "scout_vfx.h"
#include "heat_sounds.h"
/* EXOLab integration: native keyboard input for people who do not install an
 * auxiliary HD2Runtime Scout Lua addon. This uses the identical guarded
 * keyboard path already verified by Soldier; no engine animation writes here.
 * The Scout's native_mobility.h still owns animation safety verification. */
__declspec(dllimport) void* __stdcall LoadLibraryA(const char*);
typedef short (__stdcall *ExoAsyncKey)(int);
static ExoAsyncKey exo_scout_key;
static void exo_scout_keys_tick(HfMod*mod,float dt,void*unused){
 (void)mod;(void)dt;(void)unused;
 if(!exo_scout_key){void*lib=LoadLibraryA("user32.dll");
  if(lib)exo_scout_key=(ExoAsyncKey)GetProcAddress(lib,"GetAsyncKeyState");}
 if(!exo_scout_key)return;
 uint32_t keys=4u;
 if(!__atomic_load_n(&nm_menu_visible,__ATOMIC_ACQUIRE) && ss_unit){
  if(exolab_binding_down(ML_BIND_SPRINT))keys|=1u;
  if(exo_scout_key('W')&0x8000)keys|=32u;
  if(exo_scout_key('S')&0x8000)keys|=64u;
  if(exo_scout_key('A')&0x8000)keys|=128u;
  if(exo_scout_key('D')&0x8000)keys|=256u;
  if(exolab_binding_down(ML_BIND_JETS))keys|=16u;
  if((keys&32u)&&!(keys&(64u|128u|256u)))keys|=2u;
 }
 scout_native_input(keys);
}


/* Register-time changes get private component records, unlike edits to
 * the stock Patriot. Values here apply to each newly spawned Scout. */
static const HfSet kScoutBalance[] = {
    {HF_FIELD(Health, health),                    HF_I32(1200)},
    {HF_FIELD(Health, constitution),              HF_I32(1200)},
    {HF_FIELD(Health, armor_118),                 HF_U32(4)},
    {HF_FIELD(Health, zone_4_armor),             HF_U32(2)},
    {HF_FIELD(Health, zone_5_armor),             HF_U32(2)},
    {HF_FIELD(Health, zone_4_health),            HF_I32(385)},
    {HF_FIELD(Health, zone_5_health),            HF_I32(385)},
    {HF_FIELD(Health, zone_4_constitution),      HF_I32(385)},
    {HF_FIELD(Health, zone_5_constitution),      HF_I32(385)},
    {HF_FIELD(Rotation, rotation_turn_speed),    HF_F32(105.0f)},
    {0}
};

static const HfEntityDef kChassis = {
    .size = sizeof(HfEntityDef),
    .name = "somethinglurks/scout031/custom/chassis",
    .base = HF_ENTITY_EXO45_PATRIOT_EXOSUIT,
    .unit = "somethinglurks/scout031/custom/staging_unit",
    .set = kScoutBalance,
    .own_all = 1,
    .designation = "EXO-45S",
    .title = "Scout Frame",
    .description = "Fast-turning reconnaissance chassis with reduced armor and health."
};

static void retain_donor(HfMod *mod, const char *label, HfRef entity) {
    const HfApi *api = HF_API(mod);
    const HfLoadoutPackage *pkg = hf_record(mod, entity, HfLoadoutPackage);
    if (!pkg || !pkg->package) {
        api->log(mod, "EXOLAB SCOUT donor %s has no private LoadoutPackage (may inherit)", label);
        return;
    }
    if (!api->load_package(mod, pkg->package)) {
        api->log(mod, "EXOLAB SCOUT package request for %s FAILED: %s", label, api->last_log(mod));
    } else {
        api->log(mod, "EXOLAB SCOUT donor %s package requested=%016llx",
                 label, (unsigned long long)pkg->package);
    }
}

#include "../frames/scout_weapon_adapter.h"

void exolab_scout_warm_donors(HfMod *mod){
    retain_donor(mod, "Patriot", HF_ENTITY_EXO45_PATRIOT_EXOSUIT);
    retain_donor(mod, "stock Gatling", BASE_GATLING);
    retain_donor(mod, "Scout", g_chassis);
}

static void on_entities_ready(HfMod *mod, HfEvent event, void *user) {
    (void)event; (void)user;
    const HfApi *api = HF_API(mod);
    /* Identical donor residency sequence to v0.3.7. */
    if (!frame_ready_slots(mod, SCOUT_UNIT_ID)) return;
    sc_w_entities_ready(mod);

    const HfHealth *health = hf_record(mod, g_chassis, HfHealth);
    const HfRotation *rotation = hf_record(mod, g_chassis, HfRotation);
    if (health && rotation) {
        api->log(mod, "EXOLAB SCOUT STATS hull=%d constitution=%d bodyArmor=%u legL=%d armorL=%u legR=%d armorR=%u turn=%.1f",
                 (int)health->health, (int)health->constitution,
                 (unsigned)health->armor_118,
                 (int)health->zone_4_health, (unsigned)health->zone_4_armor,
                 (int)health->zone_5_health, (unsigned)health->zone_5_armor,
                 (double)rotation->rotation_turn_speed);
    } else {
        api->log(mod, "EXOLAB SCOUT WARNING: Health or Rotation record is missing; check Hellforge log");
    }
    api->log(mod, "EXOLAB SCOUT ready: uses=6 cooldown=120");
}

HF_MOD_EXPORT uint32_t exolab_scout_stratagem_spawned_unit(void){
 return __atomic_load_n(&nr_launcher_unit,__ATOMIC_ACQUIRE);
}
HF_MOD_EXPORT int hellforge_mod_init(const HfApi *api, HfMod *mod) {
    if (!api || api->version < 17) return 1;
 if(!frame_register_chassis(mod,&kChassis,(1u<<EXOLAB_SCOUT_POOL)-1u))return 1;
    g_payload[0] = g_chassis;
    g_payload[1] = HF_ENTITY_PELICAN_TRANSPORT;
#ifndef EXOLAB_UNIFIED_DEPLOY
    HfStratagem s = {0};
    s.size = sizeof s;
    s.base = HF_STRATAGEM_EXO45_PATRIOT;
    s.name = "somethinglurks/scout031/custom/stratagem";
    s.title = "Scout Frame";
    s.description = "Light reconnaissance exosuit with improved turning and reduced armor.";
    s.code = "DRRULDL";
    s.payload = g_payload;
    s.payload_count = 2;
    s.uses = -1;
    s.cooldown = 120.0f;
    if (!api->add_stratagem(mod, &s)) return 1;
#endif /* Standalone compatibility: a unified EXOLab build shows only the deployment beacon. */
    if (api->on(mod, HF_EVENT_ENTITIES_READY, on_entities_ready, NULL)) return 1;
    
    if (hf_on_spawn(mod,ss_spawn,NULL,0))return 1;
    if (hf_on_spawn(mod,nr_spawn,NULL,0))return 1;
    
    if (hf_on_game_loaded(mod,nm_game_loaded,NULL))return 1;
    if (hf_on_game_loaded(mod,jt_game_loaded,NULL))return 1;
    
 if (hf_on_game_thread(mod,nr_launcher_tick,NULL))return 1;
    if (hf_on_game_thread(mod,sc_w_tick,NULL))return 1;
    if (hf_on_player_spawn(mod,ss_player,NULL,0))return 1;
    if (hf_on_player_down(mod,ss_down,NULL,0))return 1;
    if (hf_on_weapon(mod,ss_weapon,NULL,0))return 1;
    if (hf_on_game_loaded(mod,ss_game_loaded,NULL))return 1;
    
    if (hf_on_game_thread(mod,ss_tick,NULL))return 1;
    if (hf_on_game_thread(mod,exo_scout_keys_tick,NULL))return 1;
    if (hf_on_game_thread(mod,nm_tick,NULL))return 1;
    if (hf_on_game_thread(mod,jt_tick,NULL))return 1;
    if (hf_on_game_thread(mod,sj_tick,NULL))return 1;
    if (hf_on_game_thread(mod,sv_tick,NULL))return 1;
    if (hf_on_game_thread(mod,frame_visual_tick,NULL))return 1;
    if (hf_on_game_thread(mod,hs_tick,NULL))return 1;
    if (hf_on_mission_end(mod,frame_visual_end,NULL,0))return 1;
    if (hf_on_mission_end(mod,nm_mission_end,NULL,0))return 1;
    if (hf_on_mission_end(mod,jt_mission_end,NULL,0))return 1;
    if (hf_on_mission_end(mod,sj_mission_end,NULL,0))return 1;
    if (hf_on_mission_end(mod,hs_mission_end,NULL,0))return 1;
    nm_init_screen(mod);
    api->log(mod, "EXOLAB SCOUT registered chassis=%016llx unit=%016llx",
             (unsigned long long)g_chassis, (unsigned long long)SCOUT_UNIT_ID);
    return 0;
}
