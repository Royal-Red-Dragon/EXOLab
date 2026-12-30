#include "core/sdk/hellforge_mod.h"
#include "core/sdk/hellforge_content.h"
#include "core/sdk/hellforge_functions.h"
#include "core/sdk/hellforge_components.h"
#include "core/sdk/hellforge_rpcs.h"
#include "core/ml_frv_chin.h"

#define RACK_ENTITY UINT64_C(0x5052ec6a928ccf1a)
#define TOP UINT32_C(0x3e168654)
#define SHOULDER UINT32_C(0x7e32b1a4)
#define LOG "EXOLAB RRP-101 PHASE2A "

extern int exolab_entity_unit(HfMod*, uint32_t, uint64_t, uint32_t*);
static HfRef rack;
static uint64_t arm, package;
static int resident, mapped;
static float elapsed;
static HfFn_WorldSpawnUnit spawn_unit;
static HfFn_WorldLinkUnitHandles link_units;
static HfFn_UnitWorldPose world_pose;
static HfFn_UnitSetLocalPosition position;
static HfFn_UnitSetLocalRotation rotation;
static HfFn_UnitHasNode has_node;
static HfFn_UnitNode node;
static HfFn_UnitFromHandle object;
static HfFn_UnitAlive alive;
static HfFn_UnitResourceName resource;
static HfFn_WorldQueueUnitsDestroy destroy;
static HfFn_UnitLocalPose local_pose;

typedef struct {
    int used, sampled, moving;
    uint32_t entity, parent, child, shoulder;
    float wait, first[9];
    const char* waiting_for;
} Install;
static Install installs[32];
#include "exolab_service.h"
#include "exolab_crate_rearm.h"

/* Build 25480438. These slots and entry RVAs are documented together in
 * hellforge_functions.h. Accept a fallback only when the live table agrees. */
uintptr_t exolab_unit_entry(const HfApi* api, uintptr_t exe, size_t size,
                            uintptr_t table, unsigned offset, unsigned rva)
{
    uintptr_t entry=0;
    if (!table || rva>=size || api->read(table+offset,&entry,sizeof entry)) return 0;
    return entry==exe+rva ? entry : 0;
}

static void resolve_unit_table(HfMod* mod)
{
    const HfApi* api=HF_API(mod);
    size_t size=0;
    uintptr_t exe=api->module_base("helldivers2.exe",&size);
    /* The SDK identifies this Unit table in the pinned executable. */
    if (!exe || size<0x27c8f10u+0x758u) return;
    uintptr_t table=exe+0x27c8f10u;
    if (!world_pose) world_pose=(HfFn_UnitWorldPose)exolab_unit_entry(api,exe,size,table,0x90,0x1fd220);
    if (!has_node) has_node=(HfFn_UnitHasNode)exolab_unit_entry(api,exe,size,table,0x6d0,0x1fe590);
    if (!node) node=(HfFn_UnitNode)exolab_unit_entry(api,exe,size,table,0x6d8,0x1fe5e0);
    if (!alive) alive=(HfFn_UnitAlive)exolab_unit_entry(api,exe,size,table,0x720,0x1feeb0);
    if (!resource) resource=(HfFn_UnitResourceName)exolab_unit_entry(api,exe,size,table,0x750,0x1fc120);
    if (!local_pose) local_pose=(HfFn_UnitLocalPose)exolab_unit_entry(api,exe,size,table,0x18,0x1fc520);
    mapped=spawn_unit && link_units && world_pose && position && rotation && has_node &&
        node && object && alive && resource && destroy;
    static int previous=-1;
    int mask=!!world_pose | (!!has_node<<1) | (!!node<<2) | (!!alive<<3) |
        (!!resource<<4) | (!!local_pose<<5);
    if (mask!=previous) api->log(mod,LOG "TOP LINK API ready=%d pose=%d has_node=%d node=%d alive=%d resource=%d motion_probe=%d",
        mapped,!!world_pose,!!has_node,!!node,!!alive,!!resource,!!local_pose);
    previous=mask;
}

static void load_functions(HfMod* mod, HfEvent event, void* user)
{
    (void)event; (void)user;
    service_load(mod);
    carry_load(mod);
    spawn_unit=hf_fn_WorldSpawnUnit(mod); link_units=hf_fn_WorldLinkUnitHandles(mod);
    world_pose=hf_fn_UnitWorldPose(mod); position=hf_fn_UnitSetLocalPosition(mod);
    rotation=hf_fn_UnitSetLocalRotation(mod); has_node=hf_fn_UnitHasNode(mod); node=hf_fn_UnitNode(mod);
    object=hf_fn_UnitFromHandle(mod); alive=hf_fn_UnitAlive(mod); resource=hf_fn_UnitResourceName(mod);
    destroy=hf_fn_WorldQueueUnitsDestroy(mod); local_pose=hf_fn_UnitLocalPose(mod);
    resolve_unit_table(mod);
}

static void spawned(HfMod* mod, const HfSpawnEvent* event, void* user)
{
    (void)user;
    if (event && event->resource==POD_CRATE_ENTITY)crate_spawned(event->entity);
    if (!event || event->resource != rack) return;
    rack_hint=1;
    for (unsigned i=0;i<32;i++) if (installs[i].used && installs[i].entity==event->entity) return;
    for (unsigned i=0;i<32;i++) if (!installs[i].used) {
        installs[i]=(Install){.used=1,.entity=event->entity};
        HF_API(mod)->log(mod, LOG "RACK SPAWNED entity=%u", event->entity);
        return;
    }
}

static void* world_of(HfMod* mod, uint32_t unit)
{
    void* world=NULL;
    uintptr_t ptr=(uintptr_t)object(unit);
    if (!ptr || HF_API(mod)->read(ptr+0x18,&world,sizeof world)) return NULL;
    return world;
}

static void update_arm(HfMod* mod, Install* a, float dt)
{
    const HfApi* api=HF_API(mod);
    if (a->child) {
        if (!alive(a->child) || resource(a->child)!=arm) {a->used=0; return;}
        if (!alive(a->parent) || resource(a->parent)!=RACK_ENTITY) {
            void* world=world_of(mod,a->child);
            if (world) destroy(world,&a->child,1);
            a->used=0;
            return;
        }
        if (a->sampled && !a->moving) {
            const float* pose=local_pose(a->child,(int)a->shoulder);
            if (pose) for (unsigned i=0;i<9;i++) {
                float d=pose[i]-a->first[i];
                if (d*d>0.000025f) {
                    a->moving=1;
                    api->log(mod,LOG "SHOULDER MOTION observed rack=%u",a->entity);
                    break;
                }
            }
        }
        return;
    }
    a->wait+=dt;
    if (a->wait>15.f) {
        api->log(mod,LOG "TOP LINK timed out rack=%u stage=%s",a->entity,a->waiting_for ? a->waiting_for : "initialization");
        a->used=0; return;
    }
    if (!resident) { a->waiting_for="package"; return; }
    if (!exolab_entity_unit(mod,a->entity,rack,&a->parent)) { a->waiting_for="rack handle"; return; }
    if (!alive(a->parent)) { a->waiting_for="rack alive"; return; }
    if (resource(a->parent)!=RACK_ENTITY) { a->waiting_for="rack model"; return; }
    if (!has_node(a->parent,TOP)) { a->waiting_for="attach_top"; return; }
    a->waiting_for="world or top pose";
    uint32_t top=node(a->parent,TOP);
    void* world=world_of(mod,a->parent);
    const float* pose=world_pose(a->parent,(int)top);
    if (!world || !pose) return;
    uint64_t name=0;
    void* child=spawn_unit(world,&arm,&name,pose,0,0,1,0);
    if (!child || api->read((uintptr_t)child+8,&a->child,sizeof a->child) ||
        !alive(a->child) || object(a->child)!=child) {
        api->log(mod,LOG "VISUAL SPAWN failed rack=%u",a->entity); a->used=0; return;
    }
    static const float zero[3]={0,0,0}, identity[4]={0,0,0,1};
    link_units(world,a->child,0,a->parent,top);
    position(a->child,0,zero); rotation(a->child,0,identity);
    api->log(mod,LOG "TOP LINK applied rack=%u top_node=%u arm_handle=%u",a->entity,top,a->child);
    if (local_pose && has_node(a->child,SHOULDER)) {
        a->shoulder=node(a->child,SHOULDER);
        const float* pose0=local_pose(a->child,(int)a->shoulder);
        if (pose0) {for (unsigned i=0;i<9;i++) a->first[i]=pose0[i]; a->sampled=1;}
    }
}

static void tick(HfMod* mod,float dt,void* user)
{
    (void)user;
    crate_rearm_tick(mod,dt,HF_API(mod)->game_state(mod));
    elapsed+=dt;
    if (elapsed<(mapped ? 0.1f : 1.f)) return;
    if (!mapped) resolve_unit_table(mod);
    float step=elapsed; elapsed=0;
    const HfApi* api=HF_API(mod);
    uint32_t state=api->game_state(mod);
    if(state==HF_STATE_PREPARE_MISSION || state==HF_STATE_MISSION)service_resolve_vehicles(mod);
    service_tick(mod,step,state);
    if (state==HF_STATE_SHIP) {
        for (unsigned i=0;i<32;i++) installs[i].used=0;
    }
    if (state!=HF_STATE_PREPARE_MISSION && state!=HF_STATE_MISSION) return;
    if (!resident && api->load_package(mod,package)==HF_PACKAGE_RESIDENT) {
        resident=1; api->log(mod,LOG "ANIMATED PACKAGE resident");
    }
    if (mapped && state==HF_STATE_MISSION)
        for (unsigned i=0;i<32;i++) if (installs[i].used) update_arm(mod,&installs[i],step);
}

int exolab_rrp_init(const HfApi* api,HfMod* mod)
{
    static const HfEntityDef parent={.size=sizeof parent,.name="somethinglurks/exolab/rrp/service_rack",
        .base=RACK_ENTITY,.own_all=1};
    rack=api->register_entity(mod,&parent);
    arm=api->resource_hash("somethinglurks/exolab/rrp/glb_service_arm");
    package=api->resource_hash("somethinglurks/exolab/rrp/glb_assets");
    const HfScreen carrier_hud={.size=sizeof(HfScreen),.name="EXOLab Crate Resupply",.draw=carry_draw};
    carry_screen=api->add_screen(mod,&carrier_hud);
    hf_on_game_loaded(mod,load_functions,NULL);
    hf_on_game_thread(mod,tick,NULL); hf_on_spawn(mod,spawned,NULL,0);
    if(hf_subscribe_(mod,HF_ON_MESSAGE,HF_LISTENER_(carry_receive),NULL,0))
        api->log(mod,"EXOLAB CRATE COOP: message listener unavailable.");
    hf_rpc_listen_(mod,HF_RPC_SET_HELD_CARRYABLE,carry_native_rpc,NULL,0);
    hf_rpc_listen_(mod,HF_RPC_DROP_CARRYABLE,carry_native_rpc,NULL,0);
    return 0;
}




