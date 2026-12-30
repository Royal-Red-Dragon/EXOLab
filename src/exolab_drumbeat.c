#include "core/sdk/hellforge_mod.h"
#include "core/ml_arsenal_api.h"
#include <string.h>

#define BASTION_COAX UINT64_C(0x439F9E65C18567DA)
#define HMG_ROUND HF_PROJECTILE_MG206_HEAVY_MACHINE_GUN
#define HMG_DAMAGE HF_DAMAGE_FRV_AND_5_OTHERS

const MlArsenalApi* mechlab_get_arsenal_api(uint32_t abi);

typedef struct {
    const char *equipment, *model;
    HfRef donor;
    unsigned position;
    HfRef entity;
    int ready, published;
} Arm;
static Arm arms[] = {
    {"somethinglurks.weapon.heavy-machine-gun-left", "somethinglurks/exolab/hmg/left_arm",
     UINT64_C(0xe5f64dcc3bfe9dd1), ML_W_POSITION_LEFT},
    {"somethinglurks.weapon.heavy-machine-gun-right", "somethinglurks/exolab/hmg/right_arm",
     UINT64_C(0xff9878576a4c543b), ML_W_POSITION_RIGHT}
};
static const char* const owned[] = {"WeaponMagazineComponentData", "ProjectileWeaponComponentData",
    "WeaponDataComponentData", "HealthComponentData", NULL};
static unsigned round_id, damage_id;
static int entities_ready, projectiles_ready, configured;
static float retry;
static HfFn_AttachToUnit original_attach;
static HfFn_EntityDescriptor describe_entity;
static HfMod *mount_mod;
static uint32_t chin_delivery_logged;
uint64_t exolab_chin_mg_resource(void);


static void attach_with_weapon_roll(void* manager, uint32_t child, uint32_t link,
                                   uint32_t node, const float* offset,
                                   const float* rotation, float blend) {
    uint64_t resource = 0;
    if (child && child!=UINT32_MAX) {
        const uint8_t* descriptor = describe_entity(child);
        if (descriptor) memcpy(&resource, descriptor, sizeof(resource));
    }
    /* The mount already owns this gun entity. Its scene-graph link is made
       by chin_mg_bind against the verified barrel after boarding. */
    if (resource && resource==exolab_chin_mg_resource()) {
        if (child!=chin_delivery_logged) {
            chin_delivery_logged=child;
            HF_API(mount_mod)->log(mount_mod,
                "EXOLAB CHIN DELIVERY: deferred native attachment entity=%u node=%u",child,node);
        }
        return;
    }
    if (rotation && resource && resource == arms[1].entity) {
        /* Incoming rotation times a half turn around the arm's local +Y (forward). */
        _Alignas(16) const float corrected[4] = {
            -rotation[2], rotation[3], rotation[0], -rotation[1]
        };
        original_attach(manager, child, link, node, offset, corrected, blend);
        return;
    }
    original_attach(manager, child, link, node, offset, rotation, blend);
}

static void install_roll_test(HfMod* mod, HfEvent event, void* user) {
    (void)event;
    (void)user;
    mount_mod=mod;
    describe_entity = hf_fn_EntityDescriptor(mod);
    if (!describe_entity || hf_hook_AttachToUnit(mod, attach_with_weapon_roll, &original_attach, 0)) {
        HF_API(mod)->log(mod, "EXOLAB ARM MOUNT: roll correction unavailable");
        return;
    }
    HF_API(mod)->log(mod, "EXOLAB ARM MOUNT: Drumbeat right roll and deferred chin attachment enabled");
}

static void retain(HfMod* mod, HfRef id) {
    const HfLoadoutPackage* p = hf_record(mod, id, HfLoadoutPackage);
    if (p && p->package) HF_API(mod)->load_package(mod, p->package);
}

extern void exolab_arm_problem(const char *,const char *);
static void drumbeat_problem(const char *why){
 for(unsigned i=0;i<2;i++)exolab_arm_problem(arms[i].equipment,why);
}
/* add_projectile cloned MG-206 before live Bastion overrides. Keep that row intact. */
static const char *configure_round(HfMod *mod){
 const HfApi *api=HF_API(mod);
 const HfProjectileSettings *shot=(const void*)api->projectile_row(round_id);
 const HfDamageInfo *damage=(const void*)api->damage_row(damage_id);
 if(!shot || shot->type!=round_id || round_id==HMG_ROUND)return "Private MG-206 projectile missing or mismatched.";
 if(!damage || damage->id!=damage_id || shot->damage!=damage_id)return "Private MG-206 damage link failed verification.";
 api->log(mod,"EXOLAB Drumbeat: fixed donor=%u private=%u damage=%u",HMG_ROUND,round_id,damage_id);
 return NULL;
}

static int configure_arm(HfMod* mod, Arm* a, const HfProjectileWeapon* coax, const HfWeaponMagazine* feed) {
    HfProjectileWeapon* gun = hf_record(mod, a->entity, HfProjectileWeapon);
    HfWeaponMagazine* belt = hf_record(mod, a->entity, HfWeaponMagazine);
    HfWeaponData* handling = hf_record(mod, a->entity, HfWeaponData);
    const HfUnit* visual = hf_record(mod, a->entity, HfUnit);
    const char *why=NULL;
    if(!visual)why="Drumbeat unit record missing. Verify the EXOLab install.";
    else if(visual->unit!=HF_API(mod)->resource_hash(a->model))why="Drumbeat model ID mismatch. Check for mixed EXOLab versions.";
    else if(!gun || gun==coax || gun==hf_record(mod,a->donor,HfProjectileWeapon))why="Drumbeat firing record missing or shared with its donor.";
    else if(!belt || belt==feed || belt==hf_record(mod,a->donor,HfWeaponMagazine))why="Drumbeat magazine missing or shared with its donor.";
    else if(!handling || handling==hf_record(mod,a->donor,HfWeaponData))why="Drumbeat handling record missing or shared with Emancipator.";
    if(why){exolab_arm_problem(a->equipment,why);return 0;}
    gun->projectile = round_id;
    gun->weapon_function_projectile_type = round_id;
    gun->projectile_entity = 0;
    gun->speed_multiplier = coax->speed_multiplier;
    gun->infinite_ammo = 0;
    gun->spinup_time = 0;
    for (unsigned i=0; i<3; i++) gun->fire_rate[i] = 500.0f;
    gun->muzzle_flash = coax->muzzle_flash;
    gun->ejection_effect = gun->casing_effect = gun->link_effect = 0;
    gun->casing_audio_event = 0;
    gun->shockwave_type = coax->shockwave_type;
    gun->use_midi_event_system = coax->use_midi_event_system;
    gun->fire_loop_start_audio_event = coax->fire_loop_start_audio_event;
    gun->fire_loop_stop_audio_event = coax->fire_loop_stop_audio_event;
    gun->fire_single_audio_event = coax->fire_single_audio_event;
    gun->fire_single_audio_event_mode4 = coax->fire_single_audio_event_mode4;
    gun->fire_single_audio_event_mode7 = coax->fire_single_audio_event_mode7;
    belt->magazine_type = feed->magazine_type;
    belt->first_projectile = round_id;
    for (unsigned i=0; i<32; i++) belt->pattern[i] = feed->pattern[i] ? round_id : 0;
    belt->capacity = 800;
    belt->chambered = 0;
    belt->starting_magazines = belt->max_magazines = 0;
    handling->fire_modes[0] = 1;
    handling->horizontal_spread = handling->vertical_spread = 2.0f;
    return 1;
}

void exolab_drumbeat_warm_donors(HfMod *mod){
        retain(mod, HF_ENTITY_EXO49_EMANCIPATOR_EXOSUIT);
        retain(mod, HF_ENTITY_TD220_BASTION_MK_XVI);
        retain(mod, BASTION_COAX);
        for (unsigned i=0; i<2; i++) retain(mod, arms[i].donor);
}

static void ready(HfMod* mod, HfEvent event, void* user) {
    (void)user;
    if (event == HF_EVENT_ENTITIES_READY) {
        entities_ready = 1;
    } else projectiles_ready = 1;
    drumbeat_problem("Drumbeat is waiting for entity and projectile data.");
    configured = 0;
    retry = 0;
    for (unsigned i=0; i<2; i++) arms[i].ready = arms[i].published = 0;
}

static void tick(HfMod* mod, float dt, void* user) {
    (void)user;
    retry -= dt;
    if (retry > 0 || !entities_ready || !projectiles_ready) return;
    retry = 1.0f;
    if (!configured) {
        const HfProjectileWeapon* coax = hf_record(mod, BASTION_COAX, HfProjectileWeapon);
        const HfWeaponMagazine* feed = hf_record(mod, BASTION_COAX, HfWeaponMagazine);
        if(!coax || !feed){drumbeat_problem(!coax?"Bastion coax firing record missing.":"Bastion coax magazine missing.");return;}
        const char *why=configure_round(mod);
        if(why){drumbeat_problem(why);return;}
        for (unsigned i=0; i<2; i++) {
            arms[i].ready = configure_arm(mod, &arms[i], coax, feed);
            HF_API(mod)->log(mod, "EXOLAB Drumbeat: %s private arm configured=%d", arms[i].equipment, arms[i].ready);
        }
        configured = 1;
    }
    const MlArsenalApi* api = mechlab_get_arsenal_api(ML_ARSENAL_ABI);
    if (!api || api->size < sizeof(*api) || api->abi != ML_ARSENAL_ABI) return;
    for (unsigned i=0; i<2; i++) {
        Arm* a = &arms[i];
        if (!a->ready || (a->published && api->resolve(a->equipment) == a->entity)) continue;
        MlExternalWeaponRegistration spec = {sizeof(spec), a->equipment, a->entity, a->donor,
                                             a->position, ML_W_FEED_MAGAZINE};
        a->published = api->register_external(mod, &spec);
        exolab_arm_problem(a->equipment,a->published?NULL:"Drumbeat mount rejected. Check the equipment manifest and private magazine.");
        if (a->published) HF_API(mod)->log(mod, "EXOLAB Drumbeat: registered %s", a->equipment);
    }
}

int exolab_drumbeat_init(const HfApi* api, HfMod* mod) {
    if (!api || !mod || api->version < 18 ||
        api->size < offsetof(HfApi, load_package) + sizeof(api->load_package)) return 1;
    HfDamage damage = {.size=sizeof(damage), .base=HMG_DAMAGE,
        .name="somethinglurks/exolab/hmg/drumbeat_damage", .scale=1.15f};
    damage_id = api->add_damage(mod, &damage);
    if (!damage_id || damage_id == HMG_DAMAGE) {drumbeat_problem("Could not allocate private MG-206 damage. Check damage table capacity.");api->log(mod,"EXOLAB Drumbeat: Could not allocate private MG-206 damage. Check damage table capacity.");return 0;}
    HfProjectile shot = {.size=sizeof(shot), .base=HMG_ROUND,
        .name="somethinglurks/exolab/hmg/drumbeat_round", .damage=damage_id};
    round_id = api->add_projectile(mod, &shot);
    if (!round_id || round_id == HMG_ROUND) {drumbeat_problem("Could not allocate private MG-206 ammunition. Check projectile capacity.");api->log(mod,"EXOLAB Drumbeat: Could not allocate private MG-206 ammunition. Check projectile capacity.");return 0;}
    for (unsigned i=0; i<2; i++) {
        Arm* a = &arms[i];
        HfEntity def = {.size=sizeof(def), .base=a->donor, .name=a->model, .unit=a->model, .own_components=owned};
        a->entity = api->add_entity(mod, &def);
        if (!a->entity || a->entity == a->donor) {drumbeat_problem("Could not create a private Drumbeat mount from Emancipator.");api->log(mod,"EXOLAB Drumbeat: Could not create a private Drumbeat mount from Emancipator.");return 0;}
    }
    if (hf_on_entities_ready(mod, ready, NULL) || hf_on_projectiles_ready(mod, ready, NULL) ||
        hf_on_game_loaded(mod, install_roll_test, NULL)) return 1;
    return hf_on_game_thread(mod, tick, NULL);
}

