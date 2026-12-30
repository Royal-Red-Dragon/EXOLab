#include "hellforge_mod.h"
#include "hellforge_functions.h"
#include "upright_rack_pose.h"

#include <string.h>
#include <math.h>
#include <stdatomic.h>

#define SHELL_UNIT   UINT64_C(0x54d1de83c7b4d84e)
#define CRATE_UNIT   UINT64_C(0x023ef3c16797cf751)
#define EAT_RACK     UINT64_C(0x0dc7a18342b62bec)
#define SUPPORT_POD  UINT64_C(0x73f8498bffdcf415)
#define EAT_PACKAGE  UINT64_C(0xde96cd7cc69628bc)
#define NAME "somethinglurks/vehicle_resupply_pod/"

#define SEAF_SMOKE_SHELL UINT64_C(0xf598598c47617605)
extern uint32_t exolab_deployment_selection_category(void);

static uint32_t pod_type;
static atomic_uint rack_pending;
static HfRef crate;
static HfRef rack;
static uint64_t payload[2];

static const HfEntityDef crate_def = {
    .size = sizeof(HfEntityDef),
    .name = NAME "crate",
    .base = SEAF_SMOKE_SHELL,
    .unit = NAME "crate_unit",
    .own_all = 1,
    .title = "Vehicle Ammunition Resupply",
};

static const HfSet empty_slots[] = {
    {HF_FIELD(HellpodRack, slot0_item), HF_U64(0)},
    {HF_FIELD(HellpodRack, slot1_item), HF_U64(0)},
    {0}
};

static const HfEntityDef rack_def = {
    .size = sizeof(HfEntityDef),
    .name = NAME "rack",
    .base = EAT_RACK,
    .own_all = 1,
    .set = empty_slots,
};

static uint64_t unit_for(const HfApi* api, uint64_t resource)
{
    uint32_t size = 0;
    uintptr_t record = api->component_record("UnitComponentData", resource, &size);
    uint64_t unit = 0;
    if (record && size == sizeof(HfUnit))
        memcpy(&unit, (const void*)record, sizeof unit);
    return unit;
}

static void entities_ready(HfMod* mod, HfEvent event, void* user)
{
    (void)event;
    (void)user;
    (void)mod;
    atomic_store(&rack_pending, 1);
}

/* RackAttach stores the item, node, position and Euler rotation in that order.
 * Keep the authored stock layout and apply corrections to the two private slots. */
typedef struct {
    uint64_t item;
    uint32_t node;
    float offset[3];
    float rotation[3];
} RackAttachPrefix;

_Static_assert(offsetof(RackAttachPrefix,rotation)==24,"RackAttach rotation");
_Static_assert(offsetof(HfHellpodRack,slot1_item)==64,"RackAttach stride");

/* The crate spans its local X/Z plane, with thickness along Y. Offsetting the
 * final pose by a local-Y quarter-turn rolls its long edge within that face.
 * Compose the rotations before converting back to the rack's Euler fields. */
static void quarter_turn_crate_face(float rotation[3])
{
    const float to_radians=0.017453292519943295f;
    const float to_degrees=57.29577951308232f;
    const float x=rotation[0]*to_radians,y=rotation[1]*to_radians,z=rotation[2]*to_radians;
    const float cx=cosf(x),sx=sinf(x),cy=cosf(y),sy=sinf(y),cz=cosf(z),sz=sinf(z);
    const float sin_y=cy*cx;
    const float clamped=fminf(1.f,fmaxf(-1.f,sin_y));
    rotation[1]=asinf(clamped)*to_degrees;
    if(fabsf(clamped)<0.999999f){
        rotation[0]=atan2f(cy*sx,-sy)*to_degrees;
        rotation[2]=atan2f(cz*sx-sz*sy*cx,-cz*sy*cx-sz*sx)*to_degrees;
    }else{
        rotation[0]=0.f;
        rotation[2]=atan2f(sz*cx-cz*sy*sx,sz*sy*sx+cz*cx)*to_degrees;
    }
}

static int align_crate_slot(HfMod* mod,HfHellpodRack* own,const HfHellpodRack* stock,unsigned index)
{
    RackAttachPrefix attach;
    const size_t at=64u*index;
    memcpy(&attach,(const uint8_t*)stock+at,sizeof attach);
    if(!attach.item || !attach.node)return 0;
    for(unsigned axis=0;axis<3;++axis)
        if(!(attach.rotation[axis]>=-360.f && attach.rotation[axis]<=360.f))return 0;
    attach.rotation[0]-=90.f; /* tip forward about local right */
    attach.rotation[2]-=90.f; /* turn right about local up */
    quarter_turn_crate_face(attach.rotation);
    /* With Rz*Ry*Rx, a local-X turn preserves the long edge. */
    attach.rotation[0]+=90.f;
    memcpy((uint8_t*)own+at+offsetof(RackAttachPrefix,rotation),attach.rotation,sizeof attach.rotation);
    HF_API(mod)->log(mod,"RESUPPLY SLOT %u: rack Euler %.1f %.1f %.1f.",index,
        (double)attach.rotation[0],(double)attach.rotation[1],(double)attach.rotation[2]);
    return 1;
}

enum { POSE_QUEUE_SIZE=32 };
static const HfApi* pose_api;
static _Atomic uint64_t rack_model;
static _Atomic uint64_t pod_model;
static HfFn_WorldLinkUnit rack_link_original;
static HfFn_WorldUnlinkUnit rack_unlink_original;
static HfFn_UnitResourceName rack_resource_name;
static HfFn_UnitWorldPose rack_world_pose;
static HfFn_UnitAlive rack_unit_alive;
static HfFn_UnitSetLocalRotation rack_set_rotation;
static struct RackPoseRequest {
    _Atomic uint64_t link;
    _Atomic uint32_t node;
} rack_pose_queue[POSE_QUEUE_SIZE];

static uint32_t rack_unit_handle(void* object)
{
    uint32_t handle=0;
    if(object)pose_api->read((uintptr_t)object+8,&handle,sizeof handle);
    return handle;
}

static int is_pod_attachment(uint64_t model)
{
    return model && (model==rack_model || model==pod_model);
}

static void record_rack_link(void* world,void* child,int32_t child_node,void* parent,uint16_t parent_node)
{
    rack_link_original(world,child,child_node,parent,parent_node);
    if(!rack_model || !rack_resource_name)return;
    uint32_t crate_unit=rack_unit_handle(child);
    if(!crate_unit || rack_resource_name(crate_unit)!=CRATE_UNIT)return;
    struct RackPoseRequest* request=&rack_pose_queue[crate_unit%POSE_QUEUE_SIZE];
    uint32_t rack_unit=rack_unit_handle(parent);
    if(child_node!=0 || !rack_unit || !is_pod_attachment(rack_resource_name(rack_unit))){
        atomic_store(&request->link,0);
        return;
    }
    atomic_store(&request->node,parent_node);
    atomic_store(&request->link,((uint64_t)crate_unit<<32)|rack_unit);
}

static void record_rack_unlink(void* world,void* child)
{
    uint32_t unit=rack_unit_handle(child);
    if(unit){
        struct RackPoseRequest* request=&rack_pose_queue[unit%POSE_QUEUE_SIZE];
        uint64_t link=atomic_load(&request->link);
        if(link>>32==unit)atomic_compare_exchange_strong(&request->link,&link,0);
    }
    rack_unlink_original(world,child);
}

static int rack_read_pose(uint32_t unit,int node,float out[16])
{
    const float* value=rack_world_pose(unit,node);
    if(!value)return 0;
    memcpy(out,value,16*sizeof(float));
    return 1;
}

static void orient_new_crates(HfMod* mod)
{
    if(!rack_model || !rack_world_pose || !rack_set_rotation || !rack_resource_name || !rack_unit_alive)return;
    for(unsigned i=0;i<POSE_QUEUE_SIZE;++i){
        struct RackPoseRequest* request=&rack_pose_queue[i];
        uint64_t link=atomic_load(&request->link);
        if(!link)continue;
        uint32_t crate_unit=(uint32_t)(link>>32),rack_unit=(uint32_t)link;
        if(!rack_unit_alive(crate_unit) || !rack_unit_alive(rack_unit) ||
           rack_resource_name(crate_unit)!=CRATE_UNIT || !is_pod_attachment(rack_resource_name(rack_unit))){
            atomic_compare_exchange_strong(&request->link,&link,0);
            continue;
        }
        float rack_pose[16],node_pose[16],crate_pose[16],basis[3][3];
        _Alignas(16) float rotation[4];
        uint32_t pending=atomic_load(&request->node),node=pending&0xffff;
        int ready=rack_read_pose(rack_unit,0,rack_pose) && rack_read_pose(rack_unit,(int)node,node_pose);
        if(ready){
            ready=(rack_read_pose(crate_unit,0,crate_pose) &&
                rack_upright_basis(rack_pose,node_pose,crate_pose,basis)) ||
                rack_upright_basis(rack_pose,node_pose,node_pose,basis);
        }
        if(!ready || !rack_matrix_to_quat(basis,rotation)){
            if((pending>>16)<30)atomic_compare_exchange_strong(&request->node,&pending,pending+0x10000);
            else if(atomic_compare_exchange_strong(&request->link,&link,0))
                HF_API(mod)->log(mod,"RESUPPLY RACK POSE: could not orient crate=%u rack=%u node=%u.",crate_unit,rack_unit,node);
            continue;
        }
        if(!atomic_compare_exchange_strong(&request->link,&link,0))continue;
        rack_set_rotation(crate_unit,0,rotation);
        HF_API(mod)->log(mod,"RESUPPLY RACK POSE: crate=%u rack=%u node=%u latch upper right.",crate_unit,rack_unit,node);
    }
}

static uintptr_t verified_unit_function(uintptr_t exe,size_t image_size,uintptr_t slot,uintptr_t rva)
{
    uintptr_t entry=0;
    if(!exe || image_size<slot+sizeof entry || image_size<=rva ||
       pose_api->read(exe+slot,&entry,sizeof entry))return 0;
    return entry==exe+rva ? entry : 0;
}

static void resolve_rack_pose_api(HfMod* mod)
{
    rack_resource_name=hf_fn_UnitResourceName(mod);
    rack_world_pose=hf_fn_UnitWorldPose(mod);
    rack_unit_alive=hf_fn_UnitAlive(mod);
    rack_set_rotation=hf_fn_UnitSetLocalRotation(mod);
    if(!rack_resource_name || !rack_world_pose || !rack_unit_alive){
        size_t image_size=0;
        uintptr_t exe=pose_api->module_base("helldivers2.exe",&image_size);
        const uintptr_t table=0x27c8f10;
        if(!rack_resource_name)rack_resource_name=(HfFn_UnitResourceName)
            verified_unit_function(exe,image_size,table+0x750,0x1fc120);
        if(!rack_world_pose)rack_world_pose=(HfFn_UnitWorldPose)
            verified_unit_function(exe,image_size,table+0x90,0x1fd220);
        if(!rack_unit_alive)rack_unit_alive=(HfFn_UnitAlive)
            verified_unit_function(exe,image_size,table+0x720,0x1feeb0);
    }
    pose_api->log(mod,"RESUPPLY RACK POSE: resource=%d pose=%d alive=%d rotation=%d.",
        !!rack_resource_name,!!rack_world_pose,!!rack_unit_alive,!!rack_set_rotation);
}

static void install_rack_pose_hooks(HfMod* mod,HfEvent event,void* user)
{
    (void)event;(void)user;
    pose_api=HF_API(mod);
    const int unlink=hf_hook_WorldUnlinkUnit(mod,record_rack_unlink,&rack_unlink_original,0);
    const int link=unlink?1:hf_hook_WorldLinkUnit(mod,record_rack_link,&rack_link_original,0);
    pose_api->log(mod,"RESUPPLY RACK POSE: native link=%d unlink=%d.",link==0,unlink==0);
}

/* Build 25480438 resolves the native SEAF pickup label from the live
 * entity's shell kind. The smoke kind resolves to localization ID 09687c34. */
typedef void (*PickupLabelFn)(void* manager,uint32_t entity,uint32_t* text_id);
static PickupLabelFn original_pickup_label;
static void (*original_carryable_label)(uint32_t,uint32_t*);
static HfFn_EntityDescriptor pickup_descriptor;
static _Atomic uint32_t crate_title;
static HfMod* pickup_mod;
static atomic_uint pickup_reported;

static void replace_crate_label(uint32_t entity,uint32_t* text_id)
{
    uint32_t title=atomic_load(&crate_title);
    if(!title || !text_id || *text_id!=UINT32_C(0x09687c34) || !pickup_descriptor)return;
    uint64_t kind=0;
    const void* descriptor=pickup_descriptor(entity);
    const HfApi* api=HF_API(pickup_mod);
    if(!descriptor || api->read((uintptr_t)descriptor,&kind,sizeof kind) || kind!=crate)return;
    *text_id=title;
    if(!atomic_exchange(&pickup_reported,1))
        api->log(pickup_mod,"RESUPPLY PICKUP LABEL: applied private title=%08x to crate entity=%u.",title,entity);

}

static void pickup_label(void* manager,uint32_t entity,uint32_t* text_id)
{
    original_pickup_label(manager,entity,text_id);
    replace_crate_label(entity,text_id);
}

static void carryable_label(uint32_t entity,uint32_t* text_id)
{
    original_carryable_label(entity,text_id);
    replace_crate_label(entity,text_id);
}

static void install_pickup_label(HfMod* mod,HfEvent event,void* user)
{
    (void)event;(void)user;
    const HfApi* api=HF_API(mod);
    pickup_mod=mod;
    size_t size=0;
    uintptr_t base=api->module_base("game.dll",&size);
    const uintptr_t rva=0x9f5900;
    pickup_descriptor=hf_fn_EntityDescriptor(mod);
    if(!pickup_descriptor || !base || size<rva+32 ||
       !api->code_matches(base+rva,"41 54 41 56 48 83 EC 28 3B 15 ?? ?? ?? ?? 4D 8B E0 4C 8B F1")){
        api->log(mod,"RESUPPLY PICKUP LABEL: native resolver unavailable.");
        return;
    }
    int rc=api->hook(mod,base+rva,(void*)pickup_label,(void**)&original_pickup_label);
    api->log(mod,"RESUPPLY PICKUP LABEL: native resolver hook=%d.",rc==0);
    const uintptr_t carry_rva=0xb5c310;
    if(size>=carry_rva+32 && api->code_matches(base+carry_rva,
        "41 54 41 55 41 56 48 83 EC 30 4C 8B 25 ?? ?? ?? ?? 45 33 F6 4C 8B EA 44 8B D9")){
        rc=api->hook(mod,base+carry_rva,(void*)carryable_label,(void**)&original_carryable_label);
        api->log(mod,"RESUPPLY PICKUP LABEL: carryable resolver hook=%d.",rc==0);
    }
}

static void name_crate_pickup(HfMod* mod)
{
    const HfApi* api=HF_API(mod);
    uint32_t stride=0,title=0;
    uintptr_t entry=api->component_record("EncyclopediaEntryComponentData",crate,&stride);
    if(!entry)entry=api->component_record("#76",crate,&stride);
    if(!entry){
        HfFn_EncyclopediaRecord lookup=hf_fn_EncyclopediaRecord(mod);
        if(lookup)entry=(uintptr_t)lookup(crate);
    }
    if(entry && !api->read(entry,&title,sizeof title) && title)
        atomic_store(&crate_title,title);
    api->log(mod,"RESUPPLY PICKUP LABEL: registered private title=%08x.",title);
}
static void configure_rack(HfMod* mod)
{
    const HfApi* api = HF_API(mod);
    uint32_t size = 0;
    uintptr_t record = api->component_record("HellpodRackComponentData", rack, &size);
    uint32_t stock_size = 0;
    uintptr_t stock_record = api->component_record("HellpodRackComponentData", EAT_RACK, &stock_size);
    if (!record || !stock_record || record == stock_record || size != sizeof(HfHellpodRack) ||
        stock_size != sizeof(HfHellpodRack)) {
        api->log(mod, "RESUPPLY RACK: private rack record unavailable.");
        return;
    }

    uint64_t stock_unit = unit_for(api, SEAF_SMOKE_SHELL);
    uint64_t private_unit = unit_for(api, crate);
    const HfHellpodRack* stock = (const HfHellpodRack*)stock_record;
    HfHellpodRack* own = (HfHellpodRack*)record;
    const int ready = stock_unit == SHELL_UNIT && private_unit == CRATE_UNIT && stock->spawn_count == 2;
    own->slot0_item = ready ? crate : 0;
    own->slot1_item = ready ? crate : 0;
    own->spawn_count = ready ? 2 : 0;
    if(ready){
        resolve_rack_pose_api(mod);
        name_crate_pickup(mod);
        pod_model=unit_for(api,SUPPORT_POD);
        rack_model=unit_for(api,rack);
        if(!rack_model)rack_model=unit_for(api,EAT_RACK);
        api->log(mod,"RESUPPLY RACK POSE: rack model=%016llx.",(unsigned long long)rack_model);
        int left=align_crate_slot(mod,own,stock,0);
        int right=align_crate_slot(mod,own,stock,1);
        api->log(mod,"RESUPPLY CRATE SETUP: rack rotations left=%d right=%d.",left,right);
    }
    api->log(mod, "RESUPPLY RACK: %s; carry donor=%016llx stock unit=%016llx crate unit=%016llx stock count=%u.",
        ready ? "two private crate slots enabled" : "empty; donor or layout unresolved",
        (unsigned long long)SEAF_SMOKE_SHELL, (unsigned long long)stock_unit,
        (unsigned long long)private_unit, stock->spawn_count);
}

static void spawned(HfMod* mod, const HfSpawnEvent* spawn, void* user)
{
    (void)user;
    const HfApi* api = HF_API(mod);
    if (spawn->resource == crate) {
        api->log(mod, "RESUPPLY CRATE: entity=%u network=%u authority=%u.",
            spawn->entity, spawn->network, spawn->authority);
    }
}

static void package_tick(HfMod* mod, float dt, void* user)
{
    (void)user;
    static float elapsed = 1.0f;
    static int last = -1;
    static unsigned attempts;
    if (last == HF_PACKAGE_RESIDENT) {
        if (atomic_exchange(&rack_pending, 0)) configure_rack(mod);
        orient_new_crates(mod);
        return;
    }
    if (attempts >= 30) return;
    elapsed += dt;
    if (elapsed < 1.0f) return;
    elapsed = 0;
    ++attempts;
    const HfApi* api = HF_API(mod);
    int state = api->load_package(mod, EAT_PACKAGE);
    if (state != last || attempts == 30)
        api->log(mod, "RESUPPLY ASSET PACKAGE: %016llx state=%d attempt=%u.",
            (unsigned long long)EAT_PACKAGE, state, attempts);
    last = state;
}

static void stratagem_used(HfMod* mod, const HfStratagemEvent* event, void* user)
{
    (void)user;
    if (event->type == pod_type || event->type == HF_STRATAGEM_GR8_RECOILLESS_RIFLE)
        HF_API(mod)->log(mod, "RESUPPLY CALL-IN CHECK: observed type=%u pod type=%u.",
            event->type, pod_type);
}

int exolab_resupply_pod_init(const HfApi* api, HfMod* mod)
{
    if (api->version < 20) return 1;

    crate = api->register_entity(mod, &crate_def);
    if (!crate) {
        api->log(mod, "RESUPPLY POD: crate registration failed; stratagem unavailable.");
        return 1;
    }
    rack = api->register_entity(mod, &rack_def);
    if (!rack) {
        api->log(mod, "RESUPPLY POD: rack registration failed; pod unavailable.");
        return 1;
    }
    if (hf_on_spawn(mod, spawned, NULL, 0) != 0) return 1;
    if (hf_on_entities_ready(mod, entities_ready, NULL) != 0) return 1;
    hf_on_game_loaded(mod,install_rack_pose_hooks,NULL);
    hf_on_game_loaded(mod,install_pickup_label,NULL);
    if (hf_on_stratagem(mod, stratagem_used, NULL, 0) != 0) return 1;
    if (hf_on_game_thread(mod, package_tick, NULL) != 0) return 1;

    payload[0] = rack;
    payload[1] = SUPPORT_POD;
    const uint32_t exolab = exolab_deployment_selection_category();
    if (!exolab) return 1;
    const HfStratagem pod = {
        .size = sizeof(HfStratagem),
        .base = HF_STRATAGEM_EAT17_EXPENDABLE_ANTITANK,
        .name = NAME "stratagem",
        .title = "Vehicle Resupply Pod",
        .icon = NAME "icon",
        .selection_category = exolab,
        .selection_order = 4, /* After the four deployment cards. */
        .description = "Delivers two ammunition crates for manual vehicle resupply.",
        .code = "DDLRU",
        .cooldown = 180.0f,
        .uses = -1,
        .payload = payload,
        .payload_count = 2,
    };
    pod_type = api->add_stratagem(mod, &pod);
    api->log(mod, "RESUPPLY POD: type=%u rack=%016llx crate=%016llx.",
        pod_type, (unsigned long long)rack, (unsigned long long)crate);
    return pod_type ? 0 : 1;
}



