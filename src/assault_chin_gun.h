#ifndef EXOLAB_ASSAULT_CHIN_GUN_H
#define EXOLAB_ASSAULT_CHIN_GUN_H

#include <math.h>

#define CHIN_UNIT "somethinglurks/exolab/assault/chin_gun"
#define CHIN_MG_MODEL "somethinglurks/exolab/assault/hidden_mg206"
#define CHIN_MG_MAGAZINE CHIN_MG_MODEL "_magazine"
#define CHIN_MG_MUZZLE UINT32_C(0x57520abf)
#define CHIN_STOCK_MAGAZINE UINT64_C(0xb7cd35e0edc15cd7)
#include "core/ml_frv_chin.h"
#define CHIN_MG_SLOT 3u
#define CHIN_SOCKET ML_FRV_CHIN_SOCKET
#define CHIN_TRAVERSE_NODE UINT32_C(0xdc21d839)
#define CHIN_ELEVATION_NODE UINT32_C(0x1b3bb0cd)
#define CHIN_BARREL_NODE UINT32_C(0xf73c553f)
#define CHIN_LAMP_SOCKET UINT32_C(0xa1462ae2)
#define CHIN_LAMP_MODEL "somethinglurks/exolab/assault/visuals/lamp_floodlight"
#define CHIN_DEG 0.01745329252f
#define CHIN_REACH 250.f

uintptr_t exolab_unit_entry(const HfApi*,uintptr_t,size_t,uintptr_t,unsigned,unsigned);
int exolab_reticle_hit(HfMod*,const float[3],const float[3],float,const uint32_t[5],float[3],float*);
static uint32_t chin_mg_mounted_entity(HfMod*,uint32_t);
uint32_t exolab_rig_attach(HfMod*,uint32_t,uint32_t,uint64_t);
int exolab_rig_live(HfMod*,uint32_t,uint64_t);
void exolab_rig_detach(HfMod*,uint32_t,uint64_t);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
typedef void* (__stdcall *ChinForeground)(void);
typedef unsigned long (__stdcall *ChinWindowProcess)(void*,unsigned long*);

typedef struct {
    uint32_t parent, child, socket, yaw_node, pitch_node, muzzle_node;
    uint32_t lamp;
    float lamp_delay;
} ChinMount;

static HfFn_WorldSpawnUnit chin_spawn;
static HfFn_WorldLinkUnitHandles chin_link;
static HfFn_WorldUnlinkUnit chin_unlink;
static HfFn_WorldQueueUnitsDestroy chin_destroy;
static HfFn_UnitSetLocalPosition chin_position;
static HfFn_UnitSetLocalRotation chin_rotation;
static HfFn_UnitWorldPose chin_pose;
static HfFn_CameraSyncFrustum chin_frustum_next;
static HfFn_CameraWorldToScreen chin_project;
static HfMod *chin_camera_mod;
static uint32_t chin_reticle_active,chin_focal_bits,utility_camera_in_use,arm_camera_in_use;
void exolab_utility_camera_use(int enabled){
    __atomic_store_n(&utility_camera_in_use,!!enabled,__ATOMIC_RELEASE);
}
static uint64_t chin_reticle_position;
static int chin_lock_forward,chin_lock_key_down;
static uint32_t chin_mount_candidate;
static float chin_mount_settle;
static HfFn_UnitHasNode chin_has;
static HfFn_UnitNode chin_node;
static HfFn_UnitAlive chin_alive;
static HfFn_UnitResourceName chin_resource;
static HfFn_UnitFromHandle chin_object;
static HfFn_UpdateUnit chin_update;
static HfFn_MainWorld chin_main_world;
static ChinForeground chin_foreground;
static ChinWindowProcess chin_window_process;
static uint64_t chin_model, chin_lamp_model, chin_package;
static HfFn_WeaponApplyReplicatedTrigger chin_mg_trigger;
static HfFn_MagazineRounds chin_mg_rounds;
static HfFn_SetWielder chin_mg_set_wielder;
static uint64_t chin_mg_model;
static uint32_t chin_mg_observer_audio;
int exolab_post_chin_audio(HfMod *,uint32_t,uint32_t,uint32_t,int);
static uint64_t chin_mg_aim_binding;
static float chin_retry, chin_mg_retry;
static int chin_api_ready, chin_mg_slot_ready, chin_mg_logged_wait, chin_mg_wielder_warning;
static ChinMount chin_mounts[8];
static struct ChinDelivery {
    uint32_t entity, unit;
    float age, still, last[3];
} chin_deliveries[NR_MAX];
static float chin_delivery_elapsed;

typedef struct {
    uint32_t entity, child, mount, muzzle, assigned_wielder;
    int held;
} ChinMgBinding;
static ChinMgBinding chin_mg;

static void chin_mg_register(HfMod *mod) {
    static const char *const own[]={
        "ProjectileWeaponComponentData", "WeaponCustomizationComponentData",
        "WeaponMagazineComponentData", NULL
    };
    const HfEntity def={.size=sizeof def,.base=HF_ENTITY_MG206_HEAVY_MACHINE_GUN,
        .name=CHIN_MG_MODEL "/weapon",.unit=CHIN_MG_MODEL,.own_components=own};
    chin_mg_entity=HF_API(mod)->add_entity(mod,&def);
    if (chin_mg_entity==HF_ENTITY_MG206_HEAVY_MACHINE_GUN) chin_mg_entity=0;
    if (!chin_mg_entity)
        HF_API(mod)->log(mod,"EXOLAB ASSAULT CHIN MG206: donor registration unavailable");
}

static int chin_resolve_nodes(HfMod *mod) {
    if (chin_api_ready) return 1;
    const HfApi *api = HF_API(mod);
    size_t size = 0;
    uintptr_t exe = api->module_base("helldivers2.exe", &size);
    if (!exe || size != 60719104u) return 0;
    uintptr_t table = exe + 0x27c8f10u;
    if (!chin_pose) chin_pose=(HfFn_UnitWorldPose)exolab_unit_entry(api,exe,size,table,0x90,0x1fd220);
    if (!chin_has) chin_has=(HfFn_UnitHasNode)exolab_unit_entry(api,exe,size,table,0x6d0,0x1fe590);
    if (!chin_node) chin_node=(HfFn_UnitNode)exolab_unit_entry(api,exe,size,table,0x6d8,0x1fe5e0);
    if (!chin_alive) chin_alive=(HfFn_UnitAlive)exolab_unit_entry(api,exe,size,table,0x720,0x1feeb0);
    if (!chin_resource) chin_resource=(HfFn_UnitResourceName)exolab_unit_entry(api,exe,size,table,0x750,0x1fc120);
    chin_api_ready = chin_pose && chin_has && chin_node && chin_alive && chin_resource &&
        chin_spawn && chin_link && chin_destroy && chin_position && chin_rotation &&
        chin_object && chin_update && chin_main_world;
    if (chin_api_ready) api->log(mod, "EXOLAB ASSAULT CHIN GUN: rig API ready");
    return chin_api_ready;
}

void exolab_arm_camera_use(int enabled){
    __atomic_store_n(&arm_camera_in_use,!!enabled,__ATOMIC_RELEASE);
}

/* Observe the rendered lens only when its projection agrees with the main
   world's forward and right axes. The callback does not retain a camera pointer. */
static void chin_observe_frustum(void *camera) {
    chin_frustum_next(camera);
    if (!camera || (!__atomic_load_n(&chin_reticle_active,__ATOMIC_ACQUIRE) &&
         !__atomic_load_n(&utility_camera_in_use,__ATOMIC_ACQUIRE) &&
         !__atomic_load_n(&arm_camera_in_use,__ATOMIC_ACQUIRE) &&
         !__atomic_load_n(&ac_hsg_pulse,__ATOMIC_ACQUIRE) &&
         !__atomic_load_n(&ac_amc_unit,__ATOMIC_ACQUIRE)) ||
        !chin_main_world) return;
    void *world=chin_main_world();
    float view[16];
    if (!world || !scout_read(chin_camera_mod,(uintptr_t)world+0x230920u,view,sizeof view) ||
        view[15]!=1.f) return;
    _Alignas(16) float point[4]={0},screen[4]={0};
    for (unsigned i=0;i<3;i++) point[i]=view[12+i]+30.f*view[4+i];
    if (!chin_project(screen,camera,point,1080,1080) ||
        !(screen[0]>532.f && screen[0]<548.f && screen[1]>532.f && screen[1]<548.f)) return;
    float centre_x=screen[0],centre_y=screen[1];
    for (unsigned i=0;i<3;i++) point[i]+=3.f*view[i];
    if (!chin_project(screen,camera,point,1080,1080) ||
        !(screen[0]>560.f && screen[0]<860.f && screen[1]>532.f && screen[1]<548.f)) return;
    float focal=(screen[0]-centre_x)/108.f;
    for (unsigned i=0;i<3;i++) point[i]+=3.f*(view[8+i]-view[i]);
    if (!chin_project(screen,camera,point,1080,1080) ||
        !(screen[0]>532.f && screen[0]<548.f)) return;
    float up=screen[1]-centre_y;
    if (up<0.f) up=-up;
    if (!(up>100.f*focal && up<116.f*focal)) return;
    __atomic_store_n(&chin_focal_bits,ac_bits(focal),__ATOMIC_RELEASE);
    __atomic_store_n(&ac_amc_main_camera,(uintptr_t)camera,__ATOMIC_RELEASE);
}

/* Reuse the same main-world camera as the working chin reticle. */
int exolab_utility_camera(HfMod *mod,float view[16],float *focal) {
    if(!chin_main_world)return 0;
    void *world=chin_main_world();
    if(!world || !scout_read(mod,(uintptr_t)world+0x230920u,view,16*sizeof(float)) || view[15]!=1.f)return 0;
    for(unsigned i=0;i<3;i++){
        const float *axis=view+4*i;
        float length=axis[0]*axis[0]+axis[1]*axis[1]+axis[2]*axis[2];
        if(!(length>.95f && length<1.05f))return 0;
    }
    union {uint32_t bits;float value;} sample={.bits=__atomic_load_n(&chin_focal_bits,__ATOMIC_ACQUIRE)};
    *focal=(sample.value>.2f && sample.value<2.f)?sample.value:.714f;
    return 1;
}

static void chin_game_loaded(HfMod *mod,HfEvent event,void *user) {
    (void)event;
    (void)user;
    const HfApi *api = HF_API(mod);
    chin_spawn=hf_fn_WorldSpawnUnit(mod);
    chin_link=hf_fn_WorldLinkUnitHandles(mod);
    chin_unlink=hf_fn_WorldUnlinkUnit(mod);
    chin_destroy=hf_fn_WorldQueueUnitsDestroy(mod);
    chin_position=hf_fn_UnitSetLocalPosition(mod);
    chin_rotation=hf_fn_UnitSetLocalRotation(mod);
    chin_pose=hf_fn_UnitWorldPose(mod);
    chin_has=hf_fn_UnitHasNode(mod);
    chin_node=hf_fn_UnitNode(mod);
    chin_alive=hf_fn_UnitAlive(mod);
    chin_resource=hf_fn_UnitResourceName(mod);
    chin_object=hf_fn_UnitFromHandle(mod);
    chin_update=hf_fn_UpdateUnit(mod);
    chin_main_world=hf_fn_MainWorld(mod);
    chin_camera_mod=mod;
    chin_project=hf_fn_CameraWorldToScreen(mod);
    if (chin_project && !chin_frustum_next)
        hf_hook_CameraSyncFrustum(mod,chin_observe_frustum,&chin_frustum_next,0);
    chin_mg_trigger=hf_fn_WeaponApplyReplicatedTrigger(mod);
    chin_mg_rounds=hf_fn_MagazineRounds(mod);
    chin_mg_set_wielder=hf_fn_SetWielder(mod);
    chin_mg_model=api->resource_hash(CHIN_MG_MODEL);
    chin_model=api->resource_hash(CHIN_UNIT);
    chin_lamp_model=api->resource_hash(CHIN_LAMP_MODEL);
    chin_package=api->resource_hash(CHIN_UNIT "_assets");
    void *user32=LoadLibraryA("user32.dll");
    if (user32) {
        chin_foreground=(ChinForeground)GetProcAddress(user32,"GetForegroundWindow");
        chin_window_process=(ChinWindowProcess)GetProcAddress(user32,"GetWindowThreadProcessId");
    }
    chin_resolve_nodes(mod);
    api->log(mod,"EXOLAB ASSAULT CHIN MG206: trigger=%d unlink=%d wielder=%d",!!chin_mg_trigger,!!chin_unlink,!!chin_mg_set_wielder);
}

static void chin_entities_ready(HfMod *mod) {
    assault_load_donor(mod,HF_ENTITY_MG206_HEAVY_MACHINE_GUN);
    chin_mg_slot_ready=0;
    chin_mg_logged_wait=0;
    chin_mg_retry=0.f;
}

static void chin_mg_prepare(HfMod *mod,float dt) {
    if (chin_mg_slot_ready || !chin_mg_entity || !chin_mg_trigger || !chin_unlink || !chin_mg_set_wielder ||
        !chin_mg_model || !chin_resolve_nodes(mod)) return;
    chin_mg_retry-=dt;
    if (chin_mg_retry>0.f) return;
    chin_mg_retry=1.f;
    const HfApi *api=HF_API(mod);
    const HfRef donor=HF_ENTITY_MG206_HEAVY_MACHINE_GUN;
    const HfLoadoutPackage *package=hf_record(mod,donor,HfLoadoutPackage);
    if (package && package->package &&
        api->load_package(mod,package->package)!=HF_PACKAGE_RESIDENT) return;
    if (api->load_package(mod,chin_package)!=HF_PACKAGE_RESIDENT) return;
    const HfMount *mount=hf_record(mod,g_chassis,HfMount);
    const HfUnit *unit=hf_record(mod,chin_mg_entity,HfUnit);
    const HfProjectileWeapon *stock=hf_record(mod,donor,HfProjectileWeapon);
    HfProjectileWeapon *gun=hf_record(mod,chin_mg_entity,HfProjectileWeapon);
    const HfWeaponMagazine *stock_mag=hf_record(mod,donor,HfWeaponMagazine);
    HfWeaponMagazine *mag=hf_record(mod,chin_mg_entity,HfWeaponMagazine);
    HfWeaponCustomization *custom=hf_record(mod,chin_mg_entity,HfWeaponCustomization);
    if (!mount || mount==hf_record(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,HfMount) ||
        (mount->slot3_entity && mount->slot3_entity!=chin_mg_entity) ||
        (mount->slot3_attach_node && mount->slot3_attach_node!=CHIN_SOCKET) ||
        !unit || unit->unit!=chin_mg_model || !stock || !gun || gun==stock ||
        !stock_mag || !mag || mag==stock_mag ||
        !(gun->fire_single_audio_event || gun->fire_loop_start_audio_event) || gun->projectile_entity) {
        if (!chin_mg_logged_wait) {
            chin_mg_logged_wait=1;
            api->log(mod,"EXOLAB ASSAULT CHIN MG206: waiting for private mount and native donor records");
        }
        return;
    }
    HfField capacity=HF_LITERAL(HfField) HF_FIELD(WeaponMagazine,capacity);
    HfValue count=HF_LITERAL(HfValue) HF_U32(ML_CHIN_CAPACITY);
    int mag_status=api->set_live(mod,chin_mg_entity,&capacity,&count,0);
    if (mag_status!=HF_APPLIES_RESPAWN && mag_status!=HF_APPLIES_NOW) {
        if (chin_mg_logged_wait!=3) {
            chin_mg_logged_wait=3;
            api->log(mod,"EXOLAB ASSAULT CHIN MG206: private magazine capacity refused (%d)",mag_status);
        }
        return;
    }
    mag->chambered=0;
    mag->starting_magazines=0;
    mag->max_magazines=0;
    gun->fire_node=CHIN_MG_MUZZLE;
    if (custom && custom!=hf_record(mod,donor,HfWeaponCustomization)) {
        uint64_t magazine=api->resource_hash(CHIN_MG_MAGAZINE);
        if (custom->magazine_unit==CHIN_STOCK_MAGAZINE) custom->magazine_unit=magazine;
        if (custom->magazine_secondary_unit==CHIN_STOCK_MAGAZINE) custom->magazine_secondary_unit=magazine;
    }
    HfField node=HF_LITERAL(HfField) HF_FIELD(Mount,slot3_attach_node);
    HfValue socket=HF_LITERAL(HfValue) HF_U32(CHIN_SOCKET);
    HfField slot=HF_LITERAL(HfField) HF_FIELD(Mount,slot3_entity);
    HfValue weapon=HF_LITERAL(HfValue) HF_U64(chin_mg_entity);
    for(unsigned player=0;player<EXOLAB_SQUAD_SIZE;player++){
        const HfRef chassis=frame_chassis[player];
        const HfMount *own=hf_record(mod,chassis,HfMount);
        if(!own || own==hf_record(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,HfMount) ||
           (own->slot3_entity && own->slot3_entity!=chin_mg_entity) ||
           (own->slot3_attach_node && own->slot3_attach_node!=CHIN_SOCKET))continue;
        int node_result=api->set_live(mod,chassis,&node,&socket,0);
        int slot_result=node_result==HF_APPLIES_RESPAWN?
            api->set_live(mod,chassis,&slot,&weapon,0):0;
        if(slot_result!=HF_APPLIES_RESPAWN){
            if(!own->slot3_entity && node_result==HF_APPLIES_RESPAWN){
                HfValue zero=HF_LITERAL(HfValue) HF_U32(0);
                api->set_live(mod,chassis,&node,&zero,0);
            }
            if(chin_mg_logged_wait!=2){
                chin_mg_logged_wait=2;
                api->log(mod,"EXOLAB ASSAULT CHIN MG206: player slot %u mount refused (%d/%d)",
                         player+1u,node_result,slot_result);
            }
            continue;
        }
        chin_mg_slot_ready|=1u<<player;
    }
    if(!chin_mg_slot_ready)return;
    chin_mg_observer_audio=gun->fire_single_audio_event;
    api->log(mod,"EXOLAB ASSAULT CHIN MG206: mounted variants=%x spare slot %u donor=%016llx audio=%08x/%08x/%08x midi=%u muzzle=%08x capacity=%u donor_capacity=%u",
        (unsigned)chin_mg_slot_ready,
        CHIN_MG_SLOT,(unsigned long long)chin_mg_entity,gun->fire_loop_start_audio_event,
        gun->fire_loop_stop_audio_event,gun->fire_single_audio_event,(unsigned)gun->use_midi_event_system,gun->fire_node,
        ML_CHIN_CAPACITY,stock_mag->capacity);
}

static void *chin_world(HfMod *mod,uint32_t unit) {
    void *world=0, *object=chin_object(unit);
    if (!object || !scout_read(mod,(uintptr_t)object+0x18u,&world,sizeof world)) return 0;
    return world;
}

static void chin_remove(HfMod *mod,ChinMount *mount) {
    exolab_rig_detach(mod,mount->lamp,chin_lamp_model);
    if (mount->child && chin_alive(mount->child) && chin_resource(mount->child)==chin_model) {
        void *world=chin_world(mod,mount->child);
        if (world) chin_destroy(world,&mount->child,1);
    }
    *mount=(ChinMount){0};
}

static int chin_mount(HfMod *mod,ChinMount *mount,uint32_t parent) {
    const HfApi *api=HF_API(mod);
    if (!chin_alive(parent) || chin_resource(parent)!=ASSAULT_UNIT ||
        !chin_has(parent,CHIN_SOCKET)) return 0;
    uint32_t socket=chin_node(parent,CHIN_SOCKET);
    void *world=chin_world(mod,parent);
    _Alignas(16) float pose[16];
    if (!world || !scout_read(mod,(uintptr_t)chin_pose(parent,(int)socket),pose,sizeof pose)) return 0;
    uint64_t name=0;
    uint64_t model=chin_model;
    void *object=chin_spawn(world,&model,&name,pose,0,0,1,0);
    uint32_t child=0;
    if (!object || !scout_read(mod,(uintptr_t)object+8u,&child,sizeof child) ||
        !chin_alive(child) || chin_object(child)!=object) return 0;
    if (!chin_has(child,CHIN_TRAVERSE_NODE) || !chin_has(child,CHIN_ELEVATION_NODE) ||
        !chin_has(child,CHIN_BARREL_NODE)) {
        chin_destroy(world,&child,1);
        api->log(mod,"EXOLAB ASSAULT CHIN GUN: private unit missing traverse, elevation or barrel node");
        return 0;
    }
    *mount=(ChinMount){.parent=parent,.child=child,.socket=socket,.lamp_delay=.75f,
        .yaw_node=chin_node(child,CHIN_TRAVERSE_NODE),
        .pitch_node=chin_node(child,CHIN_ELEVATION_NODE),
        .muzzle_node=chin_node(child,CHIN_BARREL_NODE)};
    _Alignas(16) const float zero[3]={0,0,0}, identity[4]={0,0,0,1};
    chin_link(world,child,0,parent,socket);
    chin_position(child,0,zero);
    chin_rotation(child,0,identity);
    api->log(mod,"EXOLAB ASSAULT CHIN GUN: mounted parent=%u child=%u socket=%u nodes=%u/%u/%u",
        parent,child,socket,mount->yaw_node,mount->pitch_node,mount->muzzle_node);
    return 1;
}

static void chin_lamp_tick(HfMod *mod,ChinMount *mount,int occupied,float dt) {
    if (!occupied) {
        exolab_rig_detach(mod,mount->lamp,chin_lamp_model);
        mount->lamp=0;
        mount->lamp_delay=.75f;
        return;
    }
    if (exolab_rig_live(mod,mount->lamp,chin_lamp_model)) return;
    mount->lamp_delay-=dt;
    if (mount->lamp_delay>0.f) return;
    mount->lamp_delay=.75f;
    mount->lamp=exolab_rig_attach(mod,mount->child,CHIN_LAMP_SOCKET,chin_lamp_model);
    if (mount->lamp)
        HF_API(mod)->log(mod,"EXOLAB ASSAULT CHIN GUN: floodlight attached turret=%u light=%u",
                         mount->child,mount->lamp);
}

static float chin_dot(const float *a,const float *b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}
static float chin_limit(float value,float low,float high) {
    return value<low?low:value>high?high:value;
}

static uint32_t chin_arm_unit(HfMod *mod,uint32_t entity) {
    uint32_t unit=0;
    void *record=entity&&nm_descriptor?nm_descriptor(entity):0;
    if (record) scout_read(mod,(uintptr_t)record+12u,&unit,sizeof unit);
    return unit;
}

static int chin_input_down(int key) {
    unsigned long foreground=0;
    return chin_foreground && chin_window_process && native_sprint_key &&
        chin_window_process(chin_foreground(),&foreground) &&
        foreground==GetCurrentProcessId() && (native_sprint_key(key)&0x8000);
}

static int chin_fire_input(void){return exolab_binding_down(ML_BIND_TERTIARY);}

/* Pack an entire projection in one atomic publication for the HUD thread.
   The payload contains the projected point, radius and hit state. */
uint64_t exolab_assault_chin_reticle(void) {
    return __atomic_load_n(&chin_reticle_position,__ATOMIC_ACQUIRE);
}

static int chin_barrel_pose(HfMod *mod,uint32_t turret,uint32_t muzzle,float pose[16]) {
    if (!scout_read(mod,(uintptr_t)chin_pose(turret,(int)muzzle),pose,16*sizeof *pose) ||
        pose[15]!=1.f) return 0;
    for (unsigned i=0;i<3;i++) {
        float length=chin_dot(pose+4*i,pose+4*i);
        if (!(length>.98f && length<1.02f) ||
            !(pose[12+i]>-100000.f && pose[12+i]<100000.f)) return 0;
    }
    return 1;
}

uint64_t exolab_muzzle_marker_at_depth(HfMod *mod,const float origin[3],const float forward[3],
                                      const float camera[16],float focal,const uint32_t own[5],float focus){
    float direction[3],target[3],ray_distance=CHIN_REACH;
    const float length2=chin_dot(forward,forward);
    if(!(length2>0.0001f && length2<10000.f))return 0;
    const float inv_length=1.f/sqrtf(length2);
    for(unsigned i=0;i<3;i++){
        if(!(origin[i]>-100000.f && origin[i]<100000.f))return 0;
        direction[i]=forward[i]*inv_length;
        target[i]=origin[i]+CHIN_REACH*direction[i];
    }
    int hit=exolab_reticle_hit(mod,origin,direction,CHIN_REACH,own,target,&ray_distance);
    if(hit<0)return 0;
    /* If the camera sees a nearby body but the muzzle ray misses it, draw
       where the barrel crosses that depth. Keep the miss/clear marker. */
    const float along=chin_dot(direction,camera+4);
    if(focus>0.f && along>.05f){
        float relative[3]={origin[0]-camera[12],origin[1]-camera[13],origin[2]-camera[14]};
        const float travel=(focus-chin_dot(relative,camera+4))/along;
        if(travel>.05f && travel+1.f<ray_distance){
            for(unsigned i=0;i<3;i++)target[i]=origin[i]+travel*direction[i];
            hit=0;
        }
    }
    float delta[3];
    for(unsigned i=0;i<3;i++)delta[i]=target[i]-camera[12+i];
    const float depth=chin_dot(delta,camera+4);
    if(!(depth>.05f))return 0;
    const float scale=focal/depth;
    const float x=.5f+scale*chin_dot(delta,camera);
    const float y=.5f-scale*chin_dot(delta,camera+8);
    if(!(x>-4.f && x<4.f && y>0.f && y<1.f))return 0;
    const float radius=chin_limit(1080.f*.14f*scale,4.5f,17.f);
    const unsigned state=hit?(ray_distance<12.f?ML_CHIN_NEAR_HIT:ML_CHIN_HIT):ML_CHIN_CLEAR;
    return ml_chin_pack_reticle(x,y,radius,state);
}
uint64_t exolab_muzzle_marker(HfMod *mod,const float origin[3],const float forward[3],
                             const float camera[16],float focal,const uint32_t own[5]){
    return exolab_muzzle_marker_at_depth(mod,origin,forward,camera,focal,own,0.f);
}

static uint64_t chin_project_barrel(HfMod *mod,const ChinMount *mount,
                                   const float camera[16],const uint32_t own[5]){
    float barrel[16];
    if(!chin_barrel_pose(mod,mount->child,mount->muzzle_node,barrel))return 0;
    uint32_t lens=__atomic_load_n(&chin_focal_bits,__ATOMIC_ACQUIRE);
    float focal=.960491f;
    if(lens)__builtin_memcpy(&focal,&lens,sizeof focal);
    return exolab_muzzle_marker(mod,barrel+12,barrel+4,camera,focal,own);
}

#include "core/ml_coop_crew.h"

static uint32_t chin_crew_unit;
static MlCrewPose chin_crew_pose;
static int32_t chin_last_rounds=-1;
static float chin_shot_time;
static uint32_t chin_shots;
static struct ChinObserverShot {
 uint32_t unit,shots,weapon,weapon_unit,turret,muzzle;
 float age,native_audio_grace;
} chin_observer_shots[EXOLAB_SQUAD_SIZE-1];
static unsigned chin_audio_reports;
static void chin_observer_native_fire(uint32_t weapon){
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE-1;i++)
  if(chin_observer_shots[i].weapon==weapon)chin_observer_shots[i].native_audio_grace=.13f;
}
static uint32_t chin_mg_mounted_entity(HfMod *mod,uint32_t parent);

int exolab_chin_crew_pose(uint32_t unit,MlCrewPose *pose){
 if(!unit || unit!=chin_crew_unit)return 0;
 *pose=chin_crew_pose;
 pose->shots=chin_shots;
 if(chin_shot_time>0.f)pose->flags|=ML_CREW_SHOT;
 return 1;
}

static int chin_rotate_to(HfMod *mod,ChinMount *mount,float yaw,float pitch){
 void *turret=chin_object(mount->child),*world=chin_world(mod,mount->child);
 if(!turret || !world || world!=chin_main_world())return 0;
 _Alignas(16) const float traverse[4]={0,0,-sinf(yaw/2),cosf(yaw/2)};
 _Alignas(16) const float elevation[4]={sinf(pitch/2),0,0,cosf(pitch/2)};
 chin_rotation(mount->child,(int)mount->yaw_node,traverse);
 chin_rotation(mount->child,(int)mount->pitch_node,elevation);
 chin_update(world,turret);
 return 1;
}

static uint64_t chin_aim(HfMod *mod,ChinMount *mount) {
    float camera[16], basis[16];
    void *world=chin_world(mod,mount->child);
    if (!world || world!=chin_main_world() ||
        !scout_read(mod,(uintptr_t)world+0x230920u,camera,sizeof camera) ||
        !scout_read(mod,(uintptr_t)chin_pose(mount->parent,(int)mount->socket),basis,sizeof basis)) return 0;
    float camera_length=chin_dot(camera+4,camera+4);
    if (!(camera_length>.95f&&camera_length<1.05f&&camera[15]==1.f&&basis[15]==1.f)) return 0;
    float target[3];
    for (unsigned i=0;i<3;i++) target[i]=camera[12+i]+CHIN_REACH*camera[4+i];
    uint64_t arms=__atomic_load_n(&assault_arm_pair,__ATOMIC_ACQUIRE);
    uint32_t own[5]={mount->parent,mount->child,
        chin_arm_unit(mod,(uint32_t)arms),chin_arm_unit(mod,(uint32_t)(arms>>32)),
        chin_arm_unit(mod,chin_mg_mounted_entity(mod,ss_active_entity))};
    if(chin_lock_forward){
        if(!chin_rotate_to(mod,mount,0.f,0.f))return 0;
        chin_crew_pose=(MlCrewPose){.flags=ML_CREW_CHIN};
        return chin_project_barrel(mod,mount,camera,own);
    }
    exolab_reticle_hit(mod,camera+12,camera+4,CHIN_REACH,own,target,0);
    float delta[3], local[3];
    for (unsigned i=0;i<3;i++) delta[i]=target[i]-basis[12+i];
    for (unsigned i=0;i<3;i++) local[i]=chin_dot(delta,basis+i*4);
    if (!(chin_dot(local,local)>.01f)) return 0;
    float yaw=chin_limit(atan2f(local[0],local[1]),-90*CHIN_DEG,90*CHIN_DEG);
    float forward=local[1]*cosf(yaw)+local[0]*sinf(yaw)+0.0826f;
    float vertical=local[2]+0.6104f;
    float range=sqrtf(forward*forward+vertical*vertical);
    if (!(range>.01f)) return 0;
    float pitch=atan2f(vertical,forward)+asinf(chin_limit(0.15383f/range,-1.f,1.f));
    pitch=chin_limit(pitch,-55*CHIN_DEG,40*CHIN_DEG);
    if(!chin_rotate_to(mod,mount,yaw,pitch))return 0;
    chin_crew_pose=(MlCrewPose){ML_CREW_CHIN,yaw,pitch};
    return chin_project_barrel(mod,mount,camera,own);
}

static int chin_mg_matches(HfMod *mod,uint32_t entity,uint32_t *unit) {
    struct {uint64_t resource; uint32_t entity,unit;} identity={0};
    void *row=entity&&nm_descriptor?nm_descriptor(entity):0;
    if (!row || !scout_read(mod,(uintptr_t)row,&identity,sizeof identity) ||
        identity.entity!=entity || identity.resource!=chin_mg_entity ||
        !identity.unit || !chin_alive || !chin_resource || !chin_alive(identity.unit) ||
        chin_resource(identity.unit)!=chin_mg_model) return 0;
    *unit=identity.unit;
    return 1;
}

static int chin_mg_is_ours(HfMod *mod,uint32_t entity,uint32_t *unit) {
    return chin_mg_matches(mod,entity,unit) && HF_API(mod)->is_authority(mod,entity);
}
static int chin_mg_local_shot(uint32_t weapon){
    const uint64_t binding=__atomic_load_n(&chin_mg_aim_binding,__ATOMIC_ACQUIRE);
    return binding && (uint32_t)binding==weapon;
}

static int chin_mg_shot_pose(HfMod *mod,uint32_t weapon,float pose[16]) {
    uint64_t binding=__atomic_load_n(&chin_mg_aim_binding,__ATOMIC_ACQUIRE);
    uint32_t unit=0;
    if(!chin_mg_matches(mod,weapon,&unit))return 0;
    if(binding && (uint32_t)binding==weapon && HF_API(mod)->is_authority(mod,weapon)==1){
        uint32_t turret=(uint32_t)(binding>>32);
        return chin_alive(turret) && chin_resource(turret)==chin_model && chin_has(turret,CHIN_BARREL_NODE) &&
            chin_barrel_pose(mod,turret,chin_node(turret,CHIN_BARREL_NODE),pose);
    }
    for(unsigned i=0;i<EXOLAB_SQUAD_SIZE-1;i++){
        const struct ChinObserverShot *peer=&chin_observer_shots[i];
        if(peer->weapon!=weapon || peer->weapon_unit!=unit || !peer->turret ||
           !chin_alive(peer->turret) || chin_resource(peer->turret)!=chin_model)continue;
        return chin_barrel_pose(mod,peer->turret,peer->muzzle,pose);
    }
    return 0;
}

static uint32_t chin_mg_mounted_entity(HfMod *mod,uint32_t parent) {
    const HfApi *api=HF_API(mod);
    HfMountManager *manager=hf_global_MountManager(mod);
    uintptr_t records=0;
    uint32_t index=0,children[5],unit=0;
    if (!manager || !exolab_component_index(api,(uintptr_t)manager+0x20,parent,&index) ||
        !scout_read(mod,(uintptr_t)&manager->records,&records,sizeof records) || !records ||
        !scout_read(mod,records+24ull*index,children,sizeof children)) return 0;
    if (chin_mg_matches(mod,children[CHIN_MG_SLOT],&unit)) return children[CHIN_MG_SLOT];
    /* Match the private weapon identity, even if the engine compacts slots. */
    for (unsigned i=0;i<5;i++)if(i!=CHIN_MG_SLOT && chin_mg_matches(mod,children[i],&unit))
        return children[i];
    return 0;
}

int32_t exolab_assault_chin_ammo(HfMod *mod,uint32_t chassis,uint32_t unit) {
    if(exolab_frv_chin_resource())return exolab_frv_chin_ammo(chassis,unit);
    if(!chin_mg_entity)return 0;
    struct {uint64_t resource; uint32_t entity,unit;} frame={0};
    const void *row=chassis && unit && nm_descriptor?nm_descriptor(chassis):0;
    if (!row || !scout_read(mod,(uintptr_t)row,&frame,sizeof frame) ||
        frame.entity!=chassis || frame.unit!=unit || !frame_matches_chassis(frame.resource)) return 0;
    uint32_t gun=chin_mg_mounted_entity(mod,chassis),gun_unit=0;
    HfWeaponManager *manager=hf_global_WeaponManager(mod);
    if (!chin_mg_rounds || !manager || !chin_mg_matches(mod,gun,&gun_unit)) return -1;
    int32_t rounds=chin_mg_rounds(manager,gun);
    return rounds>=0 && rounds<=(int32_t)ML_CHIN_CAPACITY ? rounds+1 : -1;
}

static int chin_mg_get_wielder(HfMod *mod,uint32_t weapon,uint32_t *wielder) {
    const HfApi *api=HF_API(mod);
    HfWieldableManager *manager=hf_global_WieldableManager(mod);
    uintptr_t wielders=0;
    uint32_t index=0;
    return manager &&
        exolab_component_index(api,(uintptr_t)manager+0x18,weapon,&index) &&
        scout_read(mod,(uintptr_t)&manager->wielders,&wielders,sizeof wielders) && wielders &&
        scout_read(mod,wielders+4ull*index,wielder,sizeof *wielder);
}

static int chin_mg_claim_wielder(HfMod *mod,uint32_t *wielder) {
    const HfApi *api=HF_API(mod);
    if (!ss_avatar || !api->is_authority(mod,ss_avatar) ||
        !chin_mg_get_wielder(mod,chin_mg.entity,wielder)) return 0;
    if (*wielder==ss_avatar) return 1;
    if (*wielder && *wielder!=UINT32_MAX) return 0;
    chin_mg.assigned_wielder=ss_avatar;
    chin_mg_set_wielder(0,chin_mg.entity,ss_avatar);
    return chin_mg_get_wielder(mod,chin_mg.entity,wielder) && *wielder==ss_avatar;
}

static void chin_mg_set_trigger(HfMod *mod,int held) {
    if (!held) __atomic_store_n(&chin_mg_aim_binding,0u,__ATOMIC_RELEASE);
    if (held==chin_mg.held && (held || !chin_mg.assigned_wielder)) return;
    uint32_t unit=0,wielder=0;
    HfWeaponManager *manager=hf_global_WeaponManager(mod);
    if (!chin_mg_is_ours(mod,chin_mg.entity,&unit) || unit!=chin_mg.child) {
        chin_mg.held=0;
        chin_mg.assigned_wielder=0;
        return;
    }
    if (held && (!manager || !chin_mg_claim_wielder(mod,&wielder))) {
        if (!chin_mg_wielder_warning) {
            chin_mg_wielder_warning=1;
            HF_API(mod)->log(mod,"EXOLAB ASSAULT CHIN MG206: could not verify local pilot as wielder (current=%u pilot=%u)",
                wielder,ss_avatar);
        }
        return;
    }
    if (manager && held!=chin_mg.held) {
        if (held) __atomic_store_n(&chin_mg_aim_binding,
            ((uint64_t)chin_mg.mount<<32)|chin_mg.entity,__ATOMIC_RELEASE);
        uint32_t value=(uint32_t)held,cursor=0;
        chin_mg_trigger(manager,chin_mg.entity,(const uint8_t*)&value,&cursor);
        chin_mg.held=held;
        HF_API(mod)->log(mod,"EXOLAB ASSAULT CHIN MG206: Space=%d entity=%u pilot=%u trigger bytes=%u rounds=%d",
            held,chin_mg.entity,held?wielder:chin_mg.assigned_wielder,cursor,
            chin_mg_rounds?chin_mg_rounds(manager,chin_mg.entity):-1);
    }
    if (!held && chin_mg.assigned_wielder) {
        if (chin_mg_get_wielder(mod,chin_mg.entity,&wielder) && wielder==chin_mg.assigned_wielder)
            chin_mg_set_wielder(0,chin_mg.entity,0);
        chin_mg.assigned_wielder=0;
    }
}

static int chin_mg_bind(HfMod *mod,const ChinMount *mount,uint32_t entity,uint32_t child) {
    if (!chin_has(child,CHIN_MG_MUZZLE)) return 0;
    uint32_t muzzle=chin_node(child,CHIN_MG_MUZZLE);
    void *world=chin_world(mod,child);
    void *object=chin_object(child);
    void *linked_parent=NULL;
    if (!object || !world || world!=chin_main_world() || world!=chin_world(mod,mount->child) ||
        !scout_read(mod,(uintptr_t)object+0x1d0u,&linked_parent,sizeof linked_parent)) return 0;
    /* Inverse of attach_muzzle's exported bind pose, relative to the MG root.
       Both the Barrel and attach_muzzle have local +Y forward. */
    _Alignas(16) const float offset[4]={0,-1.0073528f,-0.1416004f,0};
    _Alignas(16) const float rotation[4]={0,0,0,1};
    if(linked_parent)chin_unlink(world,object);
    chin_link(world,child,0,mount->child,mount->muzzle_node);
    chin_position(child,0,offset);
    chin_rotation(child,0,rotation);
    chin_mg_wielder_warning=0;
    __atomic_store_n(&assault_chin_traces,0u,__ATOMIC_RELAXED);
    __atomic_store_n(&assault_aim_traces,0u,__ATOMIC_RELAXED);
    __atomic_store_n(&assault_send_traces,0u,__ATOMIC_RELAXED);
    chin_mg=(ChinMgBinding){.entity=entity,.child=child,.mount=mount->child,.muzzle=muzzle};
    HF_API(mod)->log(mod,"EXOLAB ASSAULT CHIN MG206: linked entity=%u child=%u muzzle=%u turret=%u barrel=%u",
        entity,child,muzzle,mount->child,mount->muzzle_node);
    return 1;
}

static int chin_mg_aligned(HfMod *mod,const ChinMount *mount) {
    float barrel[16], muzzle[16], delta[3];
    if (!scout_read(mod,(uintptr_t)chin_pose(mount->child,(int)mount->muzzle_node),barrel,sizeof barrel) ||
        !scout_read(mod,(uintptr_t)chin_pose(chin_mg.child,(int)chin_mg.muzzle),muzzle,sizeof muzzle) ||
        barrel[15]!=1.f || muzzle[15]!=1.f) return 0;
    for (unsigned i=0;i<3;i++) delta[i]=muzzle[12+i]-barrel[12+i];
    return chin_dot(delta,delta)<.15f*.15f && chin_dot(muzzle+4,barrel+4)>.97f;
}

static void chin_mg_drive(HfMod *mod,ChinMount *mount) {
    if (!mount || !chin_mg_slot_ready || !ss_active_entity || nm_menu_visible) {
        chin_mg_set_trigger(mod,0);
        return;
    }
    if (!chin_mg.entity || chin_mg.mount!=mount->child) {
        chin_mg_set_trigger(mod,0);
        if (!chin_fire_input()) return;
        uint32_t entity=chin_mg_mounted_entity(mod,ss_active_entity),child=0;
        if (chin_mg_is_ours(mod,entity,&child))
            chin_mg_bind(mod,mount,entity,child);
        return;
    }
    uint32_t child=0;
    if (!chin_mg_is_ours(mod,chin_mg.entity,&child) || child!=chin_mg.child) {
        chin_mg_set_trigger(mod,0);
        chin_mg=(ChinMgBinding){0};
        return;
    }
    chin_mg_set_trigger(mod,chin_fire_input() && chin_mg_aligned(mod,mount));
}

/* Pelican-delivered frames enter the registry before their landing. Attach
 * the plain visible turret once the local chassis has settled near ground. */
static uint32_t chin_delivered_frame(HfMod *mod,float dt){
    if(!(dt>0.f && dt<=.3f))return 0;
    chin_delivery_elapsed+=dt;
    if(chin_delivery_elapsed<.25f)return 0;
    float elapsed=chin_delivery_elapsed;
    chin_delivery_elapsed=0.f;
    uint32_t candidate=0;
    for(unsigned i=0;i<nr_count;i++){
        struct ChinDelivery *delivery=&chin_deliveries[i];
        uint32_t entity=nr_scouts[i].entity;
        if(!entity)continue;
        if(delivery->entity!=entity)*delivery=(struct ChinDelivery){.entity=entity};
        delivery->age+=elapsed;
        if(delivery->age<10.f)continue;
        uint32_t unit=0;
        if(!scout_entity_unit(mod,entity,&unit) || !chin_alive(unit) ||
           chin_world(mod,unit)!=chin_main_world())continue;
        int mounted=0;
        for(unsigned slot=0;slot<sizeof chin_mounts/sizeof *chin_mounts;slot++)
            if(chin_mounts[slot].parent==unit && chin_mounts[slot].child)mounted=1;
        if(mounted)continue;
        float point[3];
        if(!scout_root_xyz(mod,unit,point)){delivery->unit=0;delivery->still=0.f;continue;}
        float delta[3];
        for(unsigned j=0;j<3;j++){
            delta[j]=point[j]-delivery->last[j];
            delivery->last[j]=point[j];
        }
        if(delivery->unit==unit && chin_dot(delta,delta)<.04f*.04f)
            delivery->still+=elapsed;
        else delivery->still=0.f;
        delivery->unit=unit;
        if(candidate || delivery->still<.75f)continue;
        point[2]+=.5f;
        const float down[]={0.f,0.f,-1.f};
        const uint32_t own[]={unit,0,0,0,0};
        float ground[3];
        if(exolab_reticle_hit(mod,point,down,1.5f,own,ground,NULL)==1)
            candidate=unit;
    }
    return candidate;
}

static void chin_frv_prepare(HfMod *mod){
    const HfRef weapon=exolab_frv_chin_available();
    if(!weapon)return;
    const HfApi *api=HF_API(mod);
    const HfMount *stock=hf_record(mod,HF_ENTITY_EXO45_PATRIOT_EXOSUIT,HfMount);
    const HfField node=HF_FIELD(Mount,slot2_attach_node),slot=HF_FIELD(Mount,slot2_entity);
    const HfValue socket=HF_U32(CHIN_SOCKET),resource=HF_U64(weapon);
    for(unsigned i=0;i<EXOLAB_ASSAULT_POOL;i++){
        const HfRef chassis=frame_chassis[i];
        const HfMount *mount=chassis?hf_record(mod,chassis,HfMount):NULL;
        if((chin_mg_slot_ready&(1u<<i)) || !mount || mount==stock ||
           (mount->slot3_entity && mount->slot3_attach_node!=ML_SOCKET_RIGHT) ||
           (mount->slot2_entity && mount->slot2_entity!=weapon) ||
           (mount->slot2_attach_node && mount->slot2_attach_node!=CHIN_SOCKET))continue;
        if(mount->slot2_attach_node!=CHIN_SOCKET &&
           api->set_live(mod,chassis,&node,&socket,0)!=HF_APPLIES_RESPAWN)continue;
        if(mount->slot2_entity!=weapon &&
           api->set_live(mod,chassis,&slot,&resource,0)!=HF_APPLIES_RESPAWN)continue;
        chin_mg_slot_ready|=1u<<i;
        api->log(mod,"EXOLAB FRV CHIN armed variant=%u chassis=%016llx weapon=%016llx slot=2 socket=%08x",
                 i+1,(unsigned long long)chassis,(unsigned long long)weapon,CHIN_SOCKET);
    }
}

static void chin_frv_tick(HfMod *mod,uint32_t state,float dt){
    if(state==HF_STATE_SHIP){
        chin_mg_retry-=dt;
        if(chin_mg_retry<=0.f){chin_mg_retry=1.f;chin_frv_prepare(mod);}
    }
    const int piloted=state==HF_STATE_MISSION && nm_current>=0 && ss_unit && !nm_menu_visible;
    __atomic_store_n(&chin_reticle_active,(uint32_t)piloted,__ATOMIC_RELEASE);
    uint64_t reticle=0;
    MlSupportMount mount;
    float muzzle[16],camera[16],focal;
    if(piloted && !__atomic_load_n(&ac_freelook,__ATOMIC_ACQUIRE) &&
       exolab_frv_chin_mount(ss_active_entity,&mount) && mount.chassis_unit==ss_unit &&
       exolab_frv_chin_muzzle(&mount,muzzle) && exolab_utility_camera(mod,camera,&focal)){
        const uint64_t arms=__atomic_load_n(&assault_arm_pair,__ATOMIC_ACQUIRE);
        const uint32_t own[5]={ss_unit,mount.weapon_unit,chin_arm_unit(mod,(uint32_t)arms),
                              chin_arm_unit(mod,(uint32_t)(arms>>32)),0};
        reticle=exolab_muzzle_marker(mod,muzzle+12,muzzle+4,camera,focal,own);
    }
    __atomic_store_n(&chin_reticle_position,reticle,__ATOMIC_RELEASE);
}

static void chin_tick(HfMod *mod,float dt) {
    const HfApi *api=HF_API(mod);
    uint32_t state=api->game_state(mod);
    if(exolab_frv_chin_resource()){
        chin_frv_tick(mod,state,dt);
        return;
    }
    if (state==HF_STATE_SHIP) chin_mg_prepare(mod,dt);
    if (state!=HF_STATE_MISSION) {
        __atomic_store_n(&chin_reticle_active,0u,__ATOMIC_RELEASE);
        __atomic_store_n(&chin_reticle_position,0u,__ATOMIC_RELEASE);
        return;
    }
    chin_retry-=dt;
    if (!chin_api_ready) {
        if (chin_retry>0.f) return;
        chin_retry=.5f;
        if (!chin_resolve_nodes(mod)) return;
    }
    uint32_t piloted=nm_current>=0 ? ss_unit : 0, requested=piloted;
    int key_down=chin_input_down(0x61); /* VK_NUMPAD1 */
    if(piloted && !nm_menu_visible && key_down && !chin_lock_key_down){
        chin_lock_forward=!chin_lock_forward;
        api->log(mod,"EXOLAB ASSAULT CHIN GUN: dev aim=%s",chin_lock_forward?"forward":"camera");
    }
    chin_lock_key_down=key_down;
    if (requested!=chin_mount_candidate) {
        chin_mount_candidate=requested;
        chin_mount_settle=.25f;
    }
    if (chin_mount_settle>0.f) {
        chin_mount_settle-=dt;
        requested=0;
    }
    ChinMount *empty=0, *wants_mount=0;
    for (unsigned i=0;i<sizeof chin_mounts/sizeof *chin_mounts;i++) {
        ChinMount *mount=&chin_mounts[i];
        if (mount->parent && (!chin_alive(mount->parent) ||
            chin_resource(mount->parent)!=ASSAULT_UNIT))
            chin_remove(mod,mount);
        if (mount->child && (!chin_alive(mount->child) ||
            chin_resource(mount->child)!=chin_model))
            chin_remove(mod,mount);
        if (mount->parent)
            chin_lamp_tick(mod,mount,mount->parent==piloted && nm_heartbeat_age<.30f,dt);
        if (!mount->parent && !empty) empty=mount;
        if (mount->parent && mount->parent==requested) wants_mount=mount;
    }
    uint32_t delivered=chin_delivered_frame(mod,dt);
    uint32_t attachment=requested && !wants_mount?requested:delivered;
    if (attachment && empty && chin_retry<=0.f) {
        chin_retry=.5f;
        if (HF_API(mod)->load_package(mod,chin_package)==HF_PACKAGE_RESIDENT &&
            chin_mount(mod,empty,attachment)){
            if(attachment==requested)wants_mount=empty;
            else api->log(mod,"EXOLAB ASSAULT CHIN GUN: visible before boarding unit=%u",attachment);
        }
    }
    if (wants_mount && !wants_mount->child) wants_mount=0;
    int aiming=piloted && wants_mount && !nm_menu_visible;
    __atomic_store_n(&chin_reticle_active,(uint32_t)aiming,__ATOMIC_RELEASE);
    uint64_t reticle=aiming && !__atomic_load_n(&ac_freelook,__ATOMIC_ACQUIRE)?chin_aim(mod,wants_mount):0;
    __atomic_store_n(&chin_reticle_position,reticle,__ATOMIC_RELEASE);
    chin_crew_unit=aiming?piloted:0;
    chin_mg_drive(mod,piloted?wants_mount:0);
    int32_t rounds=aiming?exolab_assault_chin_ammo(mod,ss_active_entity,piloted):-1;
    chin_shot_time-=dt;
    if(rounds>=0 && chin_last_rounds>rounds && chin_mg.held){
        chin_shot_time=.075f;
        chin_shots+=(uint32_t)(chin_last_rounds-rounds);
        HfSession session={0};
        if(api->session)api->session(mod,&session);
        if(session.role==HF_SESSION_JOINER){
            uint32_t weapon=chin_mg_mounted_entity(mod,ss_active_entity),weapon_unit=0;
            chin_mg_matches(mod,weapon,&weapon_unit);
            const int played=exolab_post_chin_audio(mod,weapon_unit,piloted,chin_mg_observer_audio,1);
            if(chin_audio_reports++<12u)
                api->log(mod,"EXOLAB ASSAULT CHIN MG206: joiner pilot sound weapon=%u accepted=%d",weapon,played);
        }
    }
    if(!aiming)chin_shot_time=0.f;
    chin_last_rounds=rounds;
    for(unsigned i=0;i<EXOLAB_SQUAD_SIZE-1;i++){
        MlCrewPose pose;
        uint32_t unit=0;
        struct ChinObserverShot *shot=&chin_observer_shots[i];
        if(!exolab_coop_crew_remote(mod,i,&unit,&pose) || !(pose.flags&ML_CREW_CHIN) ||
           unit==piloted || !chin_alive(unit) || chin_resource(unit)!=ASSAULT_UNIT){
            *shot=(struct ChinObserverShot){0};
            continue;
        }
        ChinMount *remote=NULL;
        for(unsigned j=0;j<sizeof chin_mounts/sizeof *chin_mounts;j++){
            ChinMount *mount=&chin_mounts[j];
            if(mount->parent==unit && mount->child){remote=mount;break;}
        }
        if(!remote && empty && !empty->parent && chin_retry<=0.f){
            chin_retry=.5f;
            if(api->load_package(mod,chin_package)==HF_PACKAGE_RESIDENT && chin_mount(mod,empty,unit))remote=empty;
        }
        if(remote){
            if(shot->unit!=unit)*shot=(struct ChinObserverShot){.unit=unit,.age=1.f};
            for(unsigned j=0;j<nr_count;j++){
                uint32_t hull_unit=0;
                if(!scout_entity_unit(mod,nr_scouts[j].entity,&hull_unit) || hull_unit!=unit)continue;
                shot->weapon=chin_mg_mounted_entity(mod,nr_scouts[j].entity);
                chin_mg_matches(mod,shot->weapon,&shot->weapon_unit);
                shot->turret=remote->child;
                shot->muzzle=remote->muzzle_node;
                break;
            }
            if(dt>0.f && dt<.3f){
                shot->age+=dt;
                shot->native_audio_grace-=dt;
            }
            if(shot->shots!=pose.shots){
                shot->shots=pose.shots;
                if(pose.flags&ML_CREW_SHOT){
                    shot->age=0.f;
                    if(shot->native_audio_grace<=0.f){
                        const int played=exolab_post_chin_audio(mod,shot->weapon_unit,unit,chin_mg_observer_audio,0);
                        if(chin_audio_reports++<12u)
                            api->log(mod,"EXOLAB ASSAULT CHIN MG206: observer sound weapon=%u accepted=%d",shot->weapon,played);
                    }
                }
            }
            float pitch=chin_limit(pose.pitch+(shot->age<.04f?1.5f*CHIN_DEG:0.f),
                                   -55.f*CHIN_DEG,40.f*CHIN_DEG);
            chin_rotate_to(mod,remote,pose.yaw,pitch);
        }
    }

}

static void chin_end(HfMod *mod) {
    chin_lock_forward=chin_lock_key_down=0;
    chin_crew_unit=0;chin_last_rounds=-1;chin_shot_time=0.f;chin_shots=0;
    __builtin_memset(chin_observer_shots,0,sizeof chin_observer_shots);
    chin_audio_reports=0;
    __atomic_store_n(&chin_reticle_active,0u,__ATOMIC_RELEASE);
    __atomic_store_n(&chin_reticle_position,0u,__ATOMIC_RELEASE);
    __atomic_store_n(&chin_focal_bits,0u,__ATOMIC_RELEASE);
    chin_mg_set_trigger(mod,0);
    for (unsigned i=0;i<sizeof chin_mounts/sizeof *chin_mounts;i++)
        chin_remove(mod,&chin_mounts[i]);
    chin_retry=0.f;
    chin_mount_candidate=0;chin_mount_settle=0.f;
    chin_delivery_elapsed=0.f;
    __builtin_memset(chin_deliveries,0,sizeof chin_deliveries);
    chin_mg=(ChinMgBinding){0};
}

#endif
