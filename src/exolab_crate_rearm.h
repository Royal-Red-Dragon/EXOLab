#define POD_CRATE_ENTITY UINT64_C(0xc10a436717ea2da2)
#define POD_CRATE_UNIT UINT64_C(0x023ef3c16797cf751)
#define HELLDIVER_ENTITY UINT64_C(0x4d1c334d294dfa97)
#define CRATE_TRACK 64u
#define LOAD_SECONDS 6.0f

__declspec(dllimport) short __stdcall GetAsyncKeyState(int);
__declspec(dllimport) void* __stdcall GetForegroundWindow(void);
__declspec(dllimport) unsigned long __stdcall GetWindowThreadProcessId(void*,unsigned long*);
__declspec(dllimport) unsigned long __stdcall GetCurrentProcessId(void);
unsigned exolab_crate_refill_utilities(HfMod*,uint32_t,uint32_t);
void exolab_crate_utility_ammo(HfMod*,uint32_t,uint32_t,uint8_t[2]);
int exolab_crate_item_name(HfMod*,uint32_t,const char*,char*,uint32_t);
uint64_t exolab_auto_turret_resource(void);
uint64_t exolab_aux_turret_resource(void);
int exolab_game_hud_hidden(void);
void exolab_crate_audio_tick(HfMod*,uint32_t,float);
void exolab_crate_audio_complete(HfMod*,uint32_t);
void exolab_crate_audio_diagnostics(HfMod*,float);
uint32_t exolab_local_helldiver_avatar(void);
uint32_t exolab_helldiver_avatar_for_peer(uint64_t);

static HfFn_RemoveEntity consume_crate;
static HfFn_DeactivateEntity deactivate_crate;
static HfFn_UnitSetUnitVisibility show_crate;
static HfFn_UnitActorByName carry_actor_by_name;
static uint32_t carry_drop_probe;
static HfFn_WorldLinkUnit original_carry_link;
static HfFn_WorldUnlinkUnit original_carry_unlink;
static const HfApi* carry_api;
static uint64_t carry_links[CRATE_TRACK];
typedef struct {
    uint32_t entity;
    unsigned char missing,spent;
    uint32_t pending_mech,transaction,received,guns,rpc_holder;
    float pending_time;
} TrackedCrate;
static TrackedCrate crate_entities[CRATE_TRACK];
static uint32_t crate_count;
static uint32_t carry_screen;
enum { CRATE_MOUNTS=5, CRATE_POOLS=7 };
typedef struct {
    char item[72];
    const char* position;
    uint8_t percent;
} CrateRow;

typedef struct {
    CrateRow rows[CRATE_POOLS];
    unsigned count,progress;
    int visible,needs;
} CrateHud;

static CrateHud carry_hud;
static unsigned carry_hud_lock;

static uint32_t carry_handle(const void* unit_object)
{
    uint32_t handle=0;
    if(unit_object)carry_api->read((uintptr_t)unit_object+8,&handle,sizeof handle);
    return handle;
}

static void carry_link(void* world,void* child,int32_t node,void* parent,uint16_t parent_node)
{
    original_carry_link(world,child,node,parent,parent_node);
    uint32_t handle=carry_handle(child);
    if(!handle || !resource || resource(handle)!=POD_CRATE_UNIT)return;
    uint64_t link=((uint64_t)handle<<32)|carry_handle(parent);
    __atomic_store_n(&carry_links[handle%CRATE_TRACK],link,__ATOMIC_RELEASE);
}

static void carry_unlink(void* world,void* unit_object)
{
    uint32_t handle=carry_handle(unit_object);
    if(handle) {
        uint64_t* slot=&carry_links[handle%CRATE_TRACK];
        uint64_t prior=__atomic_load_n(slot,__ATOMIC_ACQUIRE);
        if(prior>>32==handle && __atomic_compare_exchange_n(slot,&prior,0,0,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED))
            __atomic_store_n(&carry_drop_probe,handle,__ATOMIC_RELEASE);
    }
    original_carry_unlink(world,unit_object);
}

static void crate_spawned(uint32_t entity)
{
    for(unsigned i=0;i<crate_count;++i)if(crate_entities[i].entity==entity)return;
    if(crate_count<CRATE_TRACK)crate_entities[crate_count++]=(TrackedCrate){entity,0};
}

static int carry_draw(void* user,const HfDraw* d,const HfInput* in,float dt)
{
    (void)user;(void)dt;
    if(in && in->closing)return 0;
    if(exolab_game_hud_hidden() || !d || !d->text || !d->rect)return 1;
    if(__atomic_exchange_n(&carry_hud_lock,1u,__ATOMIC_ACQUIRE))return 1;
    const CrateHud hud=carry_hud;
    __atomic_store_n(&carry_hud_lock,0u,__ATOMIC_RELEASE);
    if(!hud.visible)return 1;

    const float x=d->width*.5f, y=d->height*.60f;
    const float half=d->width<560.f ? d->width*.46f : 258.f;
    const float progress_y=y+27.f+hud.count*22.f;
    const HfColour ink=HF_RGBA(230,237,239,255),gold=HF_RGBA(255,214,88,255);
    d->rect(x-half,y-22.f,x+half,progress_y+(hud.needs?19.f:1.f),
            HF_RGBA(13,19,25,229),HF_RGBA(144,165,175,160),1.f);
    d->text(x,y-4.f,hud.needs ? "[RMB] HOLD TO RESUPPLY" : "AMMO FULL",
            18,HF_FACE_TITLE,HF_ALIGN_CENTRE,gold);
    for(unsigned i=0;i<hud.count;++i){
        const CrateRow* row=&hud.rows[i];
        const unsigned p=row->percent;
        char value[5];
        unsigned j=0;
        if(p>=10)value[j++]='0'+p/10;
        value[j++]='0'+p%10;value[j++]='%';value[j]=0;
        const float line_y=y+23.f+22.f*i;
        d->text(x-half+14.f,line_y,row->position,13,HF_FACE_BODY,HF_ALIGN_LEFT,ink);
        if(row->item[0] && half>110.f){
            if(d->clip_push && d->clip_pop)d->clip_push(x-half+133.f,line_y-10.f,x+half-65.f,line_y+10.f);
            d->text(x-half+133.f,line_y,row->item,14,HF_FACE_BODY,HF_ALIGN_LEFT,ink);
            if(d->clip_push && d->clip_pop)d->clip_pop();
        }
        d->text(x+half-15.f,line_y,value,15,HF_FACE_TITLE,HF_ALIGN_RIGHT,ink);
    }
    if(hud.needs){
        const float left=x-half+14.f, right=x+half-14.f;
        d->rect(left,progress_y,right,progress_y+6.f,HF_RGBA(63,76,83,255),0,0);
        if(hud.progress)d->rect(left,progress_y,left+(right-left)*hud.progress/100.f,
                               progress_y+6.f,gold,0,0);
    }
    return 1;
}

static uint32_t carry_crate(HfMod* mod,uint32_t avatar_unit,uint32_t wanted)
{
    for(unsigned i=0;i<crate_count;){
        uint32_t entity=crate_entities[i].entity,unit=0;
        if(!exolab_entity_unit(mod,entity,POD_CRATE_ENTITY,&unit) || !alive(unit)){
            if(++crate_entities[i].missing>=120)crate_entities[i]=crate_entities[--crate_count];
            else ++i;
            continue;
        }
        TrackedCrate* tracked=&crate_entities[i++];
        tracked->missing=0;
        if(tracked->spent || (wanted && entity!=wanted))continue;
        /* Late joiners can receive an already linked crate. The live
         * parent also disambiguates collisions in the hook's handle cache. */
        uintptr_t child=object?(uintptr_t)object(unit):0;
        void* parent=NULL;
        if(child && !carry_api->read(child+0x1d0,&parent,sizeof parent) && parent){
            if(carry_handle(parent)==avatar_unit)return entity;
            continue;
        }
        const uint64_t link=__atomic_load_n(&carry_links[unit%CRATE_TRACK],__ATOMIC_ACQUIRE);
        if(link==(((uint64_t)unit<<32)|avatar_unit))return entity;
    }
    return 0;
}

static ServiceTarget carry_find_mech(HfMod* mod,const float* avatar,uint32_t wanted)
{
    ServiceTarget target={0};
    const HfHealthManager* manager=hf_global_HealthManager(mod);
    uintptr_t list=0,records=0;
    uint32_t count=0;
    if(!manager || carry_api->read((uintptr_t)&manager->count,&count,4) || count>65536 ||
       carry_api->read((uintptr_t)&manager->descriptors,&list,8) || !list ||
       carry_api->read((uintptr_t)&manager->records,&records,8) || !records)return target;
    float best=1.f;
    for(uint32_t index=0;index<count;){
        uintptr_t batch[64];
        unsigned n=count-index<64?count-index:64;
        if(carry_api->read(list+8ull*index,batch,n*8)){index+=n;continue;}
        for(unsigned i=0;i<n;++i){
            ServiceEntity d;
            if(!batch[i] || carry_api->read(batch[i],&d,sizeof d) ||
               (wanted && d.entity!=wanted) ||
               (!supported_vehicle(d.resource_id) && gunner_frv) || !d.unit || !alive(d.unit))continue;
            uint32_t life=1;
            if(carry_api->read(records+0x1b8ull*(index+i)+0x19c,&life,4) || life)continue;
            const float* pose=world_pose(d.unit,0);
            if(!pose)continue;
            float dx=avatar[12]-pose[12],dy=avatar[13]-pose[13];
            const int exolab=exolab_chassis_frame(d.resource_id)!=0;
            float radius_sq=wanted?16.f:12.25f;
            float offset=0.f;
            if(exolab){
                if(dx*pose[4]+dy*pose[5]>(wanted?.75f:.25f))continue;
                radius_sq=wanted?9.f:6.25f;
                offset=1.25f;
            }else if(d.resource_id==HF_ENTITY_TD220_BASTION_MK_XVI || d.resource_id==HF_ENTITY_TD110_MAELSTROM){
                radius_sq=wanted?25.f:20.25f;
            }
            dx+=offset*pose[4];dy+=offset*pose[5];
            float dz=avatar[14]-pose[14]+offset*pose[6];
            float distance=(dx*dx+dy*dy+dz*dz)/radius_sq;
            if(distance<best && service_supported_live(mod,d)){
                best=distance;target.entity=d.entity;target.unit=d.unit;
            }
        }
        index+=n;
    }
    return target;
}

static void carry_publish(HfMod* mod,const CrateHud* hud)
{
    static int shown;
    if(__atomic_exchange_n(&carry_hud_lock,1u,__ATOMIC_ACQUIRE))return;
    carry_hud=hud?*hud:(CrateHud){0};
    __atomic_store_n(&carry_hud_lock,0u,__ATOMIC_RELEASE);
    const int visible=hud && hud->visible;
    if(visible!=shown && carry_screen){
        shown=visible;
        carry_api->screen_show(mod,carry_screen,shown);
    }
}

enum {CRATE_NET_REQUEST=0x45584352,CRATE_NET_COMPLETE=0x45584343,
      CRATE_NET_APPLY=0x45584341,CRATE_NET_ACK=0x4558434b,
      CRATE_NET_HOLD=0x45584348,CRATE_NET_LOOP=0x4558434c,
      CRATE_NET_QUERY=0x45584351,CRATE_NET_AMMO=0x45584350};
typedef struct {uint32_t kind,crate,mech,transaction,ammo_high;} CrateMessage;
static uint32_t carry_transaction;
static uint32_t carry_observer_unit;
static float carry_observer_ttl;
static uint32_t carry_query_mech,carry_query_id,carry_query_unit;
static uint8_t carry_synced_ammo[CRATE_POOLS];
static uint8_t carry_query_ammo[CRATE_POOLS];
static float carry_query_wait;

static uint32_t carry_role(HfMod* mod)
{
    HfSession session={0};
    if(carry_api->session)carry_api->session(mod,&session);
    return session.role;
}

static int carry_describe(uint32_t entity,ServiceEntity* data)
{
    uintptr_t entry=descriptor && entity?(uintptr_t)descriptor(entity):0;
    return entry && !carry_api->read(entry,data,sizeof *data) && data->entity==entity;
}

static uint32_t carry_network(HfMod* mod,uint32_t entity)
{
    ServiceEntity data;
    if(!carry_describe(entity,&data) || data.network>=0x7fff ||
       carry_api->entity_of_network(mod,data.network)!=entity)return 0x7fff;
    return data.network;
}

static TrackedCrate* carry_tracked(uint32_t entity)
{
    for(unsigned i=0;i<crate_count;++i)
        if(crate_entities[i].entity==entity)return &crate_entities[i];
    return NULL;
}

static int carry_native_rpc(HfMod* mod,const HfRpcEvent* event,void* user)
{
    (void)user;
    if(!carry_api || carry_role(mod)!=HF_SESSION_HOST)return 0;
    uint32_t avatar=exolab_helldiver_avatar_for_peer(event->sender);
    if(!avatar)return 0;
    HfRpc_set_held_carryable held;
    HfRpc_drop_carryable dropped;
    if(!hf_rpc_set_held_carryable_read(event,&held)){
        uint32_t first=(uint32_t)held.entity<0x7fff?carry_api->entity_of_network(mod,(uint32_t)held.entity):0;
        uint32_t second=(uint32_t)held.entity_2<0x7fff?carry_api->entity_of_network(mod,(uint32_t)held.entity_2):0;
        TrackedCrate* next=first==avatar?carry_tracked(second):second==avatar?carry_tracked(first):NULL;
        if(first==avatar || second==avatar){
            for(unsigned i=0;i<crate_count;++i)if(crate_entities[i].rpc_holder==avatar)crate_entities[i].rpc_holder=0;
            if(next)next->rpc_holder=avatar;
        }
    }else if(!hf_rpc_drop_carryable_read(event,&dropped)){
        uint32_t network=(uint32_t)dropped.entity;
        uint32_t entity=network<0x7fff?carry_api->entity_of_network(mod,network):0;
        for(unsigned i=0;i<crate_count;++i)
            if(crate_entities[i].rpc_holder==avatar && (entity==avatar || crate_entities[i].entity==entity))
                crate_entities[i].rpc_holder=0;
    }
    return 0;
}

static unsigned carry_fill_guns(HfMod* mod,uint32_t entity,uint32_t unit)
{
    return service_guns(mod,entity,unit,hf_global_MountManager(mod),
        hf_global_WeaponMagazines(mod),hf_global_WeaponManager(mod),1,NULL,1,0);
}

static void carry_sample_ammo(HfMod* mod,ServiceTarget target,uint8_t ammo[CRATE_POOLS],int authoritative)
{
    __builtin_memset(ammo,UINT8_MAX,CRATE_POOLS);
    service_guns(mod,target.entity,target.unit,hf_global_MountManager(mod),
        hf_global_WeaponMagazines(mod),hf_global_WeaponManager(mod),1,ammo,authoritative,0);
    if(!authoritative || carry_role(mod)==HF_SESSION_HOST)
        exolab_crate_utility_ammo(mod,target.entity,target.unit,ammo+CRATE_MOUNTS);
}

static void carry_refresh_ammo(HfMod* mod,ServiceTarget target,uint32_t role,float dt,uint8_t ammo[CRATE_POOLS])
{
    carry_sample_ammo(mod,target,ammo,0);
    if(role==HF_SESSION_SOLO || !carry_api->send)return;
    uint32_t network=carry_network(mod,target.entity);
    if(network>=0x7fff)return;
    carry_query_wait-=dt;
    if(carry_query_unit!=target.unit || carry_query_mech!=network || carry_query_wait<=0.f){
        if(carry_query_unit!=target.unit || carry_query_mech!=network)
            __builtin_memset(carry_synced_ammo,255,sizeof carry_synced_ammo);
        carry_query_mech=network;carry_query_unit=target.unit;
        if(++carry_query_id==0)++carry_query_id;
        __builtin_memset(carry_query_ammo,255,sizeof carry_query_ammo);
        CrateMessage query={CRATE_NET_QUERY,0,network,carry_query_id};
        carry_api->send(mod,HF_TO_ALL,&query,sizeof query);
        carry_query_wait=.6f;
    }
    uint8_t local[CRATE_POOLS];
    carry_sample_ammo(mod,target,local,1);
    for(unsigned i=0;i<CRATE_POOLS;++i){
        if(local[i]<=100)ammo[i]=local[i];
        else if(carry_synced_ammo[i]<=100)ammo[i]=carry_synced_ammo[i];
    }
}

static int carry_has_guns(HfMod* mod,ServiceTarget target,int authority)
{
    return service_guns(mod,target.entity,target.unit,hf_global_MountManager(mod),
        hf_global_WeaponMagazines(mod),hf_global_WeaponManager(mod),1,NULL,authority,1)!=0;
}

static CrateHud carry_prompt(HfMod* mod,ServiceTarget target,const uint8_t ammo[CRATE_POOLS])
{
    CrateHud hud={0};
    ServiceEntity hull;
    if(!carry_describe(target.entity,&hull))return hud;
    const int exolab=exolab_chassis_frame(hull.resource_id)!=0;
    const char *const arm_names[]={"LEFT ARM","RIGHT ARM"};
    const char *const arm_slots[]={"weapon.left_arm","weapon.right_arm"};
    uint32_t guns[CRATE_MOUNTS]={0};
    HfMountManager* mounts=hf_global_MountManager(mod);
    if(service_mounts(carry_api,mounts,target.entity,guns) && !exolab)
        service_stock_mounts(carry_api,mounts,target.entity,guns);
    for(unsigned i=0;i<CRATE_POOLS;++i){
        if(ammo[i]>100)continue;
        hud.visible=1;
        if(ammo[i]==100)continue;
        CrateRow* row=&hud.rows[hud.count++];
        const char* slot=NULL;
        const char* fallback=NULL;
        row->percent=ammo[i];
        hud.needs=1;
        if(i>=CRATE_MOUNTS){
            row->position=i==CRATE_MOUNTS?"SUPPORT":"AUXILIARY";
            slot=i==CRATE_MOUNTS?"utility.1":"utility.2";
        }else if(exolab && i<2){
            row->position=arm_names[i];
            slot=arm_slots[i];
        }else if(exolab){
            ServiceEntity gun;
            const uint64_t resource=carry_describe(guns[i],&gun)?gun.resource_id:0;
            if(resource && resource==exolab_frv_chin_resource()){
                row->position="CHIN GUN";
                fallback="MG-206 Heavy Machine Gun";
            }else if(resource && resource==exolab_auto_turret_resource()){
                row->position="SUPPORT";
                slot="utility.1";
            }else if(resource && resource==exolab_aux_turret_resource()){
                row->position="AUXILIARY";
                slot="utility.2";
            }else{
                row->position="MOUNTED GUN";
            }
        }else{
            static const char* mount_names[]={"MOUNT 1","MOUNT 2","MOUNT 3","MOUNT 4","MOUNT 5"};
            row->position=mount_names[i];
            ServiceEntity gun;
            const uint64_t resource=carry_describe(guns[i],&gun)?gun.resource_id:0;
            switch(resource){
                case UINT64_C(0x08f6089289c83d22): fallback="Gatling Cannon"; break;
                case UINT64_C(0x824b7e0c4c879eb5): fallback="Rocket Launcher"; break;
                case UINT64_C(0xe5f64dcc3bfe9dd1):
                case UINT64_C(0xff9878576a4c543b): fallback="Autocannon"; break;
                case UINT64_C(0x0736bee2d6328726): fallback="Flamethrower"; break;
                case UINT64_C(0x17c5d12d8d5dee2c): fallback="Anti-Tank Cannon"; break;
                case UINT64_C(0xdf51fe8d62f294be): fallback="Flak Cannon"; break;
                case UINT64_C(0x085c1edb038ec24e): fallback="MG-206 Heavy Machine Gun"; break;
            }
            if(i<2 && (hull.resource_id==presidential_exo ||
               hull.resource_id==HF_ENTITY_EXO45_PATRIOT_EXOSUIT ||
               hull.resource_id==HF_ENTITY_EXO49_EMANCIPATOR_EXOSUIT ||
               hull.resource_id==HF_ENTITY_EXO51_LUMBERER_EXOSUIT ||
               hull.resource_id==HF_ENTITY_EXO55_BREAKTHROUGH_EXOSUIT))
                row->position=arm_names[i];
            if(hull.resource_id==HF_ENTITY_M104_INCINERATOR_FRV)fallback="Mounted Flamethrower";
        }
        if(slot)exolab_crate_item_name(mod,target.entity,slot,row->item,sizeof row->item);
        if(fallback && !row->item[0]){
            unsigned n=0;
            while(n+1<sizeof row->item && fallback[n]){row->item[n]=fallback[n];++n;}
            row->item[n]=0;
        }
    }
    return hud;
}

static int carry_finish(HfMod* mod,TrackedCrate* tracked,ServiceTarget target,uint32_t role,unsigned guns)
{
    HfEntityManager* world=hf_global_EntityManager(mod);
    if(!world || !tracked || tracked->spent)return 0;
    unsigned charges=exolab_crate_refill_utilities(mod,target.entity,target.unit);
    if(!guns && !charges)return 0;
    tracked->spent=1;
    uint32_t crate_network=carry_network(mod,tracked->entity);
    if(carry_observer_unit==target.unit)carry_observer_ttl=0.f;
    exolab_crate_audio_tick(mod,0,0.f);
    exolab_crate_audio_complete(mod,target.unit);
    if(role==HF_SESSION_HOST && carry_api->send){
        CrateMessage cue={CRATE_NET_COMPLETE,crate_network,carry_network(mod,target.entity),0};
        carry_api->send(mod,HF_TO_ALL,&cue,sizeof cue);
    }
    consume_crate(world,tracked->entity);
    carry_api->log(mod,"EXOLAB CRATE REARM: crate=%u mech=%u weapon pools=%u charges=%u.",
        tracked->entity,target.entity,guns,charges);
    return 1;
}

static int carry_apply(HfMod* mod,uint32_t crate,ServiceTarget target,uint32_t role)
{
    TrackedCrate* tracked=carry_tracked(crate);
    if(!tracked || tracked->spent || tracked->transaction || !hf_global_EntityManager(mod))return 0;
    unsigned guns=carry_fill_guns(mod,target.entity,target.unit);
    if(role==HF_SESSION_SOLO || !carry_has_guns(mod,target,0))
        return carry_finish(mod,tracked,target,role,guns);
    CrateMessage msg={CRATE_NET_APPLY,carry_network(mod,crate),carry_network(mod,target.entity),++carry_transaction};
    if(!carry_api->send || msg.crate>=0x7fff || msg.mech>=0x7fff ||
       carry_api->send(mod,HF_TO_ALL,&msg,sizeof msg))return carry_finish(mod,tracked,target,role,guns);
    tracked->transaction=msg.transaction;
    tracked->pending_mech=msg.mech;
    tracked->guns=guns;
    tracked->pending_time=3.f;
    return 1;
}

/* Joiners may carry a replica without a host-side scene graph attachment.
 * Require the matching private crate and its replicated position at the carrier. */
static int carry_remote_held(HfMod* mod,uint32_t crate,uint32_t avatar_entity,uint32_t avatar_unit,const float avatar[16])
{
    if(carry_crate(mod,avatar_unit,crate)==crate)return 1;
    uint32_t unit=0;
    TrackedCrate* tracked=carry_tracked(crate);
    if(!tracked || tracked->spent || !exolab_entity_unit(mod,crate,POD_CRATE_ENTITY,&unit) || !alive(unit))return 0;
    if(tracked->rpc_holder)return tracked->rpc_holder==avatar_entity;
    const float* pose=world_pose(unit,0);
    if(!pose)return 0;
    float x=pose[12]-avatar[12],y=pose[13]-avatar[13],z=pose[14]-avatar[14];
    return x*x+y*y+z*z<3.0625f;
}

static int carry_host_message(HfMod* mod,uint64_t from)
{
    const HfLocalUser* user_state=hf_global_LocalUser(mod);
    uint64_t host=0;
    return user_state && !carry_api->read((uintptr_t)&user_state->host_peer,&host,sizeof host) && from==host;
}

static void carry_retire_replica(HfMod* mod,uint32_t network)
{
    if(network>=0x7fff)return;
    uint32_t crate=carry_api->entity_of_network(mod,network),unit=0;
    if(!crate || !exolab_entity_unit(mod,crate,POD_CRATE_ENTITY,&unit))return;
    TrackedCrate* tracked=carry_tracked(crate);
    if(tracked && tracked->spent)return;
    if(tracked)tracked->spent=1;
    HfEntityManager* world=hf_global_EntityManager(mod);
    if(world && consume_crate && carry_api->is_authority(mod,crate)==1)consume_crate(world,crate);
    if(deactivate_crate)deactivate_crate(NULL,network,0);
    if(show_crate && alive(unit))show_crate(unit,0,0);
    carry_api->log(mod,"EXOLAB CRATE COOP: retired crate replica=%u net=%u.",crate,network);
}

static void carry_receive(HfMod* mod,const HfEventInfo* info,void* user)
{
    (void)user;
    if(!carry_api || !info || info->kind!=HF_ON_MESSAGE || info->size<sizeof(HfMessageEvent) ||
       carry_api->game_state(mod)!=HF_STATE_MISSION || !world_pose || !alive)return;
    const HfMessageEvent* event=(const HfMessageEvent*)info;
    CrateMessage msg;
    if(!event->from || event->bytes!=sizeof msg)return;
    __builtin_memcpy(&msg,event->data,sizeof msg);
    if(msg.kind<CRATE_NET_APPLY || msg.kind>CRATE_NET_REQUEST)return;
    const uint32_t role=carry_role(mod);
    if(msg.kind==CRATE_NET_COMPLETE && role==HF_SESSION_JOINER && carry_host_message(mod,event->from))
        carry_retire_replica(mod,msg.crate);
    if(msg.mech>=0x7fff)return;
    uint32_t mech=carry_api->entity_of_network(mod,msg.mech);
    ServiceEntity d;
    if(!carry_describe(mech,&d) || d.network!=msg.mech || !service_supported_live(mod,d) || !alive(d.unit))return;
    uint32_t crate=msg.crate<0x7fff?carry_api->entity_of_network(mod,msg.crate):0;
    ServiceTarget target={.entity=mech,.unit=d.unit};
    if(msg.kind==CRATE_NET_QUERY && carry_api->send){
        uint8_t ammo[CRATE_POOLS];
        carry_sample_ammo(mod,target,ammo,1);
        int known=0;
        for(unsigned i=0;i<CRATE_POOLS;++i)known|=ammo[i]<=100;
        if(known){
            msg.kind=CRATE_NET_AMMO;
            msg.crate=(uint32_t)ammo[0]|((uint32_t)ammo[1]<<8)|((uint32_t)ammo[2]<<16)|((uint32_t)ammo[3]<<24);
            msg.ammo_high=(uint32_t)ammo[4]|((uint32_t)ammo[5]<<8)|((uint32_t)ammo[6]<<16);
            carry_api->send(mod,event->from,&msg,sizeof msg);
        }
        return;
    }
    if(msg.kind==CRATE_NET_AMMO){
        if(msg.mech==carry_query_mech && msg.transaction==carry_query_id && d.unit==carry_query_unit)
            for(unsigned i=0;i<CRATE_POOLS;++i){
                uint32_t packed=i<4?msg.crate:msg.ammo_high;
                uint8_t p=(uint8_t)(packed>>(8*(i%4)));
                if(p<=100){
                    if(p<carry_query_ammo[i])carry_query_ammo[i]=p;
                    carry_synced_ammo[i]=carry_query_ammo[i];
                }
            }
        return;
    }
    if(role==HF_SESSION_HOST && (msg.kind==CRATE_NET_REQUEST || msg.kind==CRATE_NET_HOLD)){
        uint32_t avatar=exolab_helldiver_avatar_for_peer(event->from),unit=0;
        float pose[16];
        const float* live=avatar && exolab_entity_unit(mod,avatar,HELLDIVER_ENTITY,&unit) && alive(unit)?
            world_pose(unit,0):NULL;
        if(live)__builtin_memcpy(pose,live,sizeof pose);
        int held=live && crate && carry_remote_held(mod,crate,avatar,unit,pose);
        int nearby=live && carry_find_mech(mod,pose,mech).entity==mech;
        if(msg.kind==CRATE_NET_HOLD && nearby && carry_tracked(crate) && carry_api->send){
            msg.kind=CRATE_NET_LOOP;
            carry_observer_unit=d.unit;carry_observer_ttl=.75f;
            carry_api->send(mod,HF_TO_ALL,&msg,sizeof msg);
        }else if(msg.kind==CRATE_NET_REQUEST){
            int applied=held && nearby && carry_apply(mod,crate,target,role);
            carry_api->log(mod,"EXOLAB CRATE COOP: carrier=%u crate=%u mech=%u held=%d range=%d accepted=%d.",
                avatar,crate,mech,held,nearby,applied);
        }
        return;
    }
    TrackedCrate* tracked=carry_tracked(crate);
    if(role==HF_SESSION_HOST && msg.kind==CRATE_NET_ACK && tracked && msg.transaction &&
       tracked->transaction==msg.transaction && tracked->pending_mech==msg.mech){
        tracked->transaction=0;tracked->pending_mech=0;
        carry_finish(mod,tracked,target,role,tracked->guns+1);
    }
    if(role!=HF_SESSION_JOINER)return;
    if(!carry_host_message(mod,event->from))return;
    if(msg.kind==CRATE_NET_LOOP){
        carry_observer_unit=d.unit;carry_observer_ttl=.75f;
    }else if(msg.kind==CRATE_NET_COMPLETE){
        if(carry_observer_unit==d.unit)carry_observer_ttl=0.f;
        exolab_crate_audio_tick(mod,0,0.f);
        exolab_crate_audio_complete(mod,d.unit);
    }else if(msg.kind==CRATE_NET_APPLY && tracked && msg.transaction &&
             tracked->received!=msg.transaction && carry_has_guns(mod,target,1)){
        tracked->received=msg.transaction;
        if(carry_fill_guns(mod,mech,d.unit)){
            msg.kind=CRATE_NET_ACK;
            carry_api->send(mod,HF_TO_HOST,&msg,sizeof msg);
        }
    }
}

static void carry_audio(HfMod* mod,uint32_t local,float dt)
{
    if(dt>0.f && dt<.25f)carry_observer_ttl-=dt;
    uint32_t unit=local?local:carry_observer_ttl>0.f?carry_observer_unit:0;
    exolab_crate_audio_tick(mod,unit,dt>0.f && dt<.25f?dt:0.f);
}
static void carry_expire(HfMod* mod,float dt)
{
    if(!(dt>0.f && dt<.25f))return;
    for(unsigned i=0;i<crate_count;++i){
        TrackedCrate* tracked=&crate_entities[i];
        if(!tracked->transaction || (tracked->pending_time-=dt)>0.f)continue;
        ServiceEntity d;
        uint32_t mech=carry_api->entity_of_network(mod,tracked->pending_mech);
        tracked->transaction=0;
        if(carry_describe(mech,&d) && d.network==tracked->pending_mech && service_supported_live(mod,d) && alive(d.unit))
            carry_finish(mod,tracked,(ServiceTarget){.entity=mech,.unit=d.unit},HF_SESSION_HOST,tracked->guns);
        tracked->pending_mech=0;
    }
}

static void crate_rearm_tick(HfMod* mod,float dt,uint32_t state)
{
    exolab_crate_audio_diagnostics(mod,dt);
    static uint32_t last_crate,last_target,last_reported;
    static float hold,audio_pulse;
    static int used;
    if(state!=HF_STATE_MISSION || !world_pose || !alive || !consume_crate ||
       !original_carry_link || !original_carry_unlink){
        if(state==HF_STATE_SHIP){
            crate_count=0;
            for(unsigned i=0;i<CRATE_TRACK;++i)__atomic_store_n(&carry_links[i],0,__ATOMIC_RELEASE);
        }
        hold=0;used=0;carry_query_unit=0;carry_observer_ttl=0.f;carry_audio(mod,0,dt);carry_publish(mod,NULL);return;
    }
    carry_expire(mod,dt);
    const uint32_t dropped=__atomic_exchange_n(&carry_drop_probe,0,__ATOMIC_ACQ_REL);
    if(dropped && carry_actor_by_name && alive(dropped) && resource && resource(dropped)==POD_CRATE_UNIT){
        uint32_t actor=carry_actor_by_name(dropped,UINT32_C(0xcae4ee78),NULL);
        carry_api->log(mod,"EXOLAB CRATE PHYSICS: detached unit=%u c_collision actor=%08x.",dropped,actor);
    }

    unsigned long pid=0;
    GetWindowThreadProcessId(GetForegroundWindow(),&pid);
    uint32_t avatar_unit=0,crate=0;
    uint32_t avatar=crate_count && pid==GetCurrentProcessId() && !exolab_game_hud_hidden()?exolab_local_helldiver_avatar():0;
    if(avatar && exolab_entity_unit(mod,avatar,HELLDIVER_ENTITY,&avatar_unit) && alive(avatar_unit))
        crate=carry_crate(mod,avatar_unit,0);
    if(crate && crate!=last_reported)carry_api->log(mod,"EXOLAB CRATE REARM: carrying crate=%u carrier=%u.",crate,avatar);
    last_reported=crate;
    const float* avatar_pose=crate?world_pose(avatar_unit,0):NULL;
    const uint32_t role=avatar_pose?carry_role(mod):HF_SESSION_SOLO;
    const int remote=role==HF_SESSION_JOINER;
    ServiceTarget target=avatar_pose?carry_find_mech(mod,avatar_pose,0):(ServiceTarget){0};
    if(!target.entity){hold=0;audio_pulse=0;carry_query_unit=0;carry_audio(mod,0,dt);carry_publish(mod,NULL);return;}

    const int down=(GetAsyncKeyState(0x02)&0x8000)!=0;
    if(!down)used=0;
    if(!down || crate!=last_crate || target.entity!=last_target)hold=0;
    last_crate=crate;last_target=target.entity;

    uint8_t percent[CRATE_POOLS];
    carry_refresh_ammo(mod,target,role,dt,percent);
    CrateHud hud=carry_prompt(mod,target,percent);
    const int needs=hud.needs;
    if(down && !used && needs && dt>0.f && dt<.25f)hold+=dt;
    if(!needs)hold=0;
    if(hold>=LOAD_SECONDS){
        exolab_crate_audio_tick(mod,0,0.f);
        used=1;
        if(remote && carry_api->send){
            CrateMessage request={CRATE_NET_REQUEST,carry_network(mod,crate),carry_network(mod,target.entity),0};
            int sent=request.crate<0x7fff && request.mech<0x7fff &&
                carry_api->send(mod,HF_TO_HOST,&request,sizeof request)==0;
            carry_api->log(mod,"EXOLAB CRATE COOP: sent=%d crate net=%u mech net=%u.",sent,request.crate,request.mech);
        }else if(!remote && carry_apply(mod,crate,target,role)){
            hold=0;carry_publish(mod,NULL);return;
        }
        hold=0;
    }
    if(hold>0.f && role!=HF_SESSION_SOLO && carry_api->send){
        audio_pulse-=dt;
        if(audio_pulse<=0.f){
            CrateMessage pulse={remote?CRATE_NET_HOLD:CRATE_NET_LOOP,carry_network(mod,crate),
                carry_network(mod,target.entity),0};
            if(pulse.mech<0x7fff && (!remote || pulse.crate<0x7fff))
                carry_api->send(mod,remote?HF_TO_HOST:HF_TO_ALL,&pulse,sizeof pulse);
            audio_pulse=.25f;
        }
    }else audio_pulse=0.f;
    carry_audio(mod,hold>0.f?target.unit:0,dt);
    hud.progress=(unsigned)(hold*100.f/LOAD_SECONDS);
    carry_publish(mod,&hud);
}

static void carry_load(HfMod* mod)
{
    carry_api=HF_API(mod);
    consume_crate=hf_fn_RemoveEntity(mod);
    deactivate_crate=hf_fn_DeactivateEntity(mod);
    show_crate=hf_fn_UnitSetUnitVisibility(mod);
    carry_actor_by_name=hf_fn_UnitActorByName(mod);
    int link=hf_hook_WorldLinkUnit(mod,carry_link,&original_carry_link,0);
    int unlink=hf_hook_WorldUnlinkUnit(mod,carry_unlink,&original_carry_unlink,0);
    carry_api->log(mod,"EXOLAB CRATE REARM: native link=%d unlink=%d remove=%d.",link==0,unlink==0,!!consume_crate);
}





