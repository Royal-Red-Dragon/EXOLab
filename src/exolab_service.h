/* A one-second service pulse reads the live HealthManager roster. This also
 * discovers vehicles that spawned before the rack or before authority changed. */
#include "core/sdk/hellforge_globals.h"
#include "core/ml_passive_rules.h"

#include "core/ml_player_deploy.h"
static HfFn_AddHealthFraction heal_vehicle;
static HfFn_MagazineRounds magazine_rounds;
static HfFn_MagazineCapacity magazine_capacity;
static HfFn_AddMagazineRounds add_rounds;
static HfFn_WeaponRoundsRecord stock_rounds_record;
static HfFn_RoundsRefill stock_rounds_refill;
static HfFn_WeaponMagazineRecord stock_magazine_record;
static HfFn_MagazineRefill stock_magazine_refill;
static HfFn_EntityDescriptor descriptor;
void exolab_turret_resupplied(HfMod *,uint32_t,int32_t);
void exolab_coop_resupply(HfMod *,uint32_t);
int exolab_howitzer_reserve(HfMod *,uint32_t,unsigned *,unsigned *);
int exolab_howitzer_restock(HfMod *,uint32_t,unsigned);
int exolab_flak_reserve(HfMod *,uint32_t,unsigned *,unsigned *);
int exolab_flak_restock(HfMod *,uint32_t,unsigned);
int exolab_crate_ammo_arm(uint64_t,unsigned);
static float service_time;
static unsigned rack_hint;

typedef struct {
    uint64_t resource_id;
    uint32_t entity, unit, network, authority;
} ServiceEntity;

typedef struct {
    uint32_t entity,unit;
    int hp, maximum;
    uintptr_t record;
    float xyz[3];
} ServiceTarget;

#include "exolab_service_vehicles.h"

static void service_load(HfMod* mod)
{
    descriptor=hf_fn_EntityDescriptor(mod);
    heal_vehicle=hf_fn_AddHealthFraction(mod);
    magazine_rounds=hf_fn_MagazineRounds(mod);
    magazine_capacity=hf_fn_MagazineCapacity(mod);
    add_rounds=hf_fn_AddMagazineRounds(mod);
    stock_rounds_record=hf_fn_WeaponRoundsRecord(mod);
    stock_rounds_refill=hf_fn_RoundsRefill(mod);
    stock_magazine_record=hf_fn_WeaponMagazineRecord(mod);
    stock_magazine_refill=hf_fn_MagazineRefill(mod);
    HF_API(mod)->log(mod,LOG "SERVICE API heal=%d magazine=%d descriptor=%d",
        !!heal_vehicle,!!(magazine_rounds && magazine_capacity && add_rounds),!!descriptor);
}

/* The component managers use eight-byte {entity,index} hash entries. */
int exolab_component_index(const HfApi* api,uintptr_t map_address,uint32_t entity,uint32_t* index)
{
    struct {uintptr_t entries; uint32_t capacity, empty, multiplier;} map;
    if (!map_address || api->read(map_address,&map,20) || !map.entries ||
        !map.capacity || map.capacity>1048576u || entity==map.empty) return 0;
    uint32_t slot=(entity*map.multiplier)%map.capacity;
    for (uint32_t i=0;i<map.capacity && i<4096;i++) {
        uint32_t row[2];
        if (api->read(map.entries+8ull*slot,row,sizeof row) || row[0]==map.empty) return 0;
        if (row[0]==entity) {
            if (row[1]>=map.capacity) return 0;
            *index=row[1]; return 1;
        }
        if (++slot==map.capacity) slot=0;
    }
    return 0;
}

static int service_index(const HfApi* api,uintptr_t manager,uint32_t entity,uint32_t* index)
{
    return manager && exolab_component_index(api,manager+0x20,entity,index);
}

static int service_amount(int current,int capacity,float boost,unsigned percentage)
{
    if (current<0 || capacity<=current || capacity>1000000) return 0;
    int dose=(int)(((capacity*(int)percentage+99)/100)*boost+.5f);
    return dose<capacity-current ? dose : capacity-current;
}

static int service_mounts(const HfApi *api,const HfMountManager *mounts,
                          uint32_t entity,uint32_t children[5])
{
    uintptr_t records;
    uint32_t index;
    return service_index(api,(uintptr_t)mounts,entity,&index) &&
        !api->read((uintptr_t)&mounts->records,&records,sizeof records) && records &&
        !api->read(records+24ull*index,children,5*sizeof children[0]);
}

static int service_supported_live(HfMod *mod,ServiceEntity hull)
{
    return service_supported_resource(mod,hull.resource_id);
}

/* Some stock vehicles mount a turret assembly that carries the actual gun.
 * Keep direct mount positions stable, and use unused slots for additional guns. */
static void service_stock_mounts(const HfApi *api,HfMountManager *mounts,uint32_t entity,uint32_t guns[5])
{
    for(unsigned i=0;i<5;++i)if(guns[i]==UINT32_MAX)guns[i]=0;
    uint32_t roots[5];
    __builtin_memcpy(roots,guns,sizeof roots);
    for(unsigned i=0;i<5;++i){
        uint32_t children[5];
        if(!roots[i] || roots[i]==entity || !service_mounts(api,mounts,roots[i],children))continue;
        for(unsigned j=0;j<5;++j){
            const uint32_t child=children[j];
            if(!child || child==UINT32_MAX || child==entity)continue;
            int duplicate=0;
            for(unsigned k=0;k<5;++k)duplicate|=guns[k]==child;
            if(duplicate)continue;
            for(unsigned k=0;k<5;++k)if(!guns[k]){guns[k]=child;break;}
        }
    }
}

static uintptr_t service_stock_rounds(HfMod *mod,uintptr_t owner,uint32_t gun,HfWeaponRounds *settings,
                                      uint32_t *rounds)
{
    if(!stock_rounds_record || !stock_rounds_refill)return 0;
    const HfApi *api=HF_API(mod);
    const HfWeaponRoundsManager *manager=hf_global_WeaponRoundsManager(mod);
    const uintptr_t feed=(uintptr_t)stock_rounds_record((void*)owner);
    if(!feed || api->read(feed,settings,sizeof *settings) || !settings->spare_rounds ||
       settings->spare_rounds>1000000u || settings->rounds_from_supply>1000000u)return 0;
    uintptr_t owners,live,verified_owner;
    uint32_t index,count;
    if(!manager ||
       api->read((uintptr_t)&manager->count,&count,sizeof count) || !count || count>8192 ||
       api->read((uintptr_t)&manager->descriptors,&owners,sizeof owners) || !owners ||
       api->read((uintptr_t)&manager->live,&live,sizeof live) || !live)return 0;
    if(!exolab_component_index(api,(uintptr_t)manager+0x28,gun,&index) || index>=count ||
       api->read(owners+8ull*index,&verified_owner,sizeof verified_owner) || verified_owner!=owner){
        for(index=0;index<count;index++)
            if(!api->read(owners+8ull*index,&verified_owner,sizeof verified_owner) && verified_owner==owner)break;
        if(index==count)return 0;
    }
    const uintptr_t row=live+20ull*index;
    if(api->read(row,rounds,sizeof *rounds) || *rounds>settings->spare_rounds)return 0;
    return row;
}

static uintptr_t service_stock_magazines(HfMod *mod,uintptr_t owner,HfWeaponMagazines *magazines,
                                         uint32_t index,HfWeaponMagazine *settings,uint32_t *reserve)
{
    if(!stock_magazine_record || !stock_magazine_refill || !magazines)return 0;
    const HfApi *api=HF_API(mod);
    uintptr_t owners,live,verified_owner;
    if(api->read((uintptr_t)&magazines->descriptors,&owners,sizeof owners) || !owners ||
       api->read(owners+8ull*index,&verified_owner,sizeof verified_owner) || verified_owner!=owner ||
       api->read((uintptr_t)&magazines->live,&live,sizeof live) || !live)return 0;
    const uintptr_t feed=(uintptr_t)stock_magazine_record((void*)owner);
    const uintptr_t row=live+12ull*index;
    if(!feed || api->read(feed,settings,sizeof *settings) || !settings->max_magazines ||
       settings->max_magazines>2047u || api->read(row,reserve,sizeof *reserve) ||
       *reserve>settings->max_magazines)return 0;
    return row;
}

static unsigned service_stock_reserve(HfMod *mod,uint32_t vehicle,uint32_t gun,uintptr_t owner,
                                      HfWeaponMagazines *magazines,uint32_t index,int magazine,
                                      unsigned percent,uint8_t *preview,int probe)
{
    const HfApi *api=HF_API(mod);
    HfWeaponMagazine mag;
    HfWeaponRounds feed;
    uint32_t before=0,after=0;
    uintptr_t row=service_stock_rounds(mod,owner,gun,&feed,&before);
    const int by_round=row!=0;
    if(!row && magazine)row=service_stock_magazines(mod,owner,magazines,index,&mag,&before);
    if(!row)return 0;
    const unsigned capacity=by_round?feed.spare_rounds:mag.max_magazines;
    const unsigned supply=by_round?feed.rounds_from_supply:mag.magazines_from_supply;
    if(probe)return 1;
    if(preview){
        const uint8_t p=(uint8_t)(100u*before/capacity);
        if(p<*preview)*preview=p;
        return 0;
    }
    const int amount=service_amount((int)before,(int)capacity,1.f,percent);
    if(!amount)return 0;
    const float scale=((float)amount+.25f)/(float)(supply?supply:1u);
    if(by_round && supply)stock_rounds_refill(0,gun,scale);
    else if(by_round){
        if(!api->write_u32_if || api->write_u32_if(mod,row,before,before+(unsigned)amount))return 0;
    }else if(supply)stock_magazine_refill(0,gun,scale);
    else {
        /* The native magazine routine grants at least one even for a zero
         * per-supply setting. Stop if the record stops changing. */
        unsigned count=before;
        for(int i=0;i<amount;i++){
            stock_magazine_refill(0,gun,1.f);
            if(api->read(row,&after,sizeof after) || after<=count || after>=capacity)break;
            count=after;
        }
    }
    if(api->read(row,&after,sizeof after) || after<=before)return 0;
    api->log(mod,LOG "REARM vehicle=%u weapon=%u reserve=%u->%u cap=%u %s",
             vehicle,gun,before,after,capacity,by_round?"rounds":"magazines");
    return 1;
}

static unsigned service_guns(HfMod* mod,uint32_t vehicle,uint32_t unit,HfMountManager* mounts,
                         HfWeaponMagazines* magazines,HfWeaponManager* weapons,int crate_load,uint8_t* preview,
                         int authority_only,int probe)
{
    const HfApi* api=HF_API(mod);
    uint32_t index, guns[5];
    if (!descriptor || !add_rounds || !magazine_rounds || !magazine_capacity ||
        !service_mounts(api,mounts,vehicle,guns))return 0;
    ServiceEntity hull;
    uintptr_t hull_desc=(uintptr_t)descriptor(vehicle);
    if(!hull_desc || api->read(hull_desc,&hull,sizeof hull) || hull.entity!=vehicle || hull.unit!=unit)
        return 0;
    const int exolab=exolab_chassis_frame(hull.resource_id)!=0;
    if(crate_load && !exolab)service_stock_mounts(api,mounts,vehicle,guns);
    unsigned changed=0;
    float boost=crate_load?1.f:ml_runtime_passives(vehicle,unit).resupply_mul;
    for (unsigned slot=0;slot<5;++slot) {
        uint32_t gun=guns[slot];
        unsigned percentage=crate_load?(!exolab || slot<2?25u:10u):5u;
        int duplicate=0;
        for (unsigned i=0;i<slot;i++) if (guns[i]==gun) duplicate=1;
        if (duplicate || !gun || gun==UINT32_MAX) continue;
        ServiceEntity child;
        uintptr_t d=(uintptr_t)descriptor(gun);
        if (!d || api->read(d,&child,sizeof child) || child.entity!=gun ||
            (probe ? ((child.authority&1u)!=(unsigned)authority_only) :
              ((!preview || authority_only) && !(child.authority&1u)))) continue;
        if(exolab && slot<2 && !exolab_crate_ammo_arm(child.resource_id,slot))continue;
        unsigned reserve=0, reserve_capacity=0;
        int howitzer=exolab_howitzer_reserve(mod,gun,&reserve,&reserve_capacity);
        if (howitzer || exolab_flak_reserve(mod,gun,&reserve,&reserve_capacity)) {
            if(probe && reserve_capacity)return 1;
            if(preview){if(reserve_capacity)preview[slot]=(uint8_t)(reserve>=reserve_capacity?100:reserve*100/reserve_capacity);continue;}
            int dose=service_amount((int)reserve,(int)reserve_capacity,boost,percentage);
            int added=!dose?0:howitzer?exolab_howitzer_restock(mod,gun,(unsigned)dose):
                exolab_flak_restock(mod,gun,(unsigned)dose);
            if (added) {
                ++changed;
                exolab_coop_resupply(mod,vehicle);
                api->log(mod,LOG "REARM vehicle=%u slot=%u weapon=%u reserve=%u->%u cap=%u",
                         vehicle,slot,gun,reserve,reserve+(unsigned)added,reserve_capacity);
            }
            continue;
        }
        const int magazine=weapons && magazines && service_index(api,(uintptr_t)magazines,gun,&index);
        if(crate_load && !exolab){
            if(hull.resource_id==gunner_frv || child.resource_id==UINT64_C(0x085c1edb038ec24e))
                percentage=100u;
            unsigned reserve_changed=service_stock_reserve(mod,vehicle,gun,d,magazines,magazine?index:0,
                magazine,percentage,preview?&preview[slot]:NULL,probe);
            if(probe && reserve_changed)return 1;
            changed+=reserve_changed;
        }
        if(!magazine)continue;
        int before=magazine_rounds(weapons,gun), capacity=magazine_capacity(NULL,gun);
        if(probe){if(capacity>0 && capacity<=1000000)return 1;continue;}
        if(preview){
            if(before>=0 && capacity>0 && capacity<=1000000){
                const uint8_t p=(uint8_t)(before>=capacity?100:before*100/capacity);
                if(p<preview[slot])preview[slot]=p;
            }
            continue;
        }
        int dose=service_amount(before,capacity,slot<2?boost:1.f,percentage);
        if (dose) {
            add_rounds(NULL,gun,dose);
            int after=magazine_rounds(weapons,gun);
            if(after>before){++changed;exolab_coop_resupply(mod,vehicle);}
            if(before==0 && after>0)exolab_turret_resupplied(mod,gun,after);
            api->log(mod,LOG "REARM vehicle=%u slot=%u weapon=%u rounds=%d->%d cap=%d",
                     vehicle,slot,gun,before,after,capacity);
        }
    }
    return changed;
}

static int within_reach(const float a[3],const float b[3])
{
    float x=a[0]-b[0],y=a[1]-b[1],z=a[2]-b[2];
    return x*x+y*y+z*z<=36.f;
}

static void service_tick(HfMod* mod,float dt,uint32_t state)
{
    if (state!=HF_STATE_MISSION) {service_time=0; if(state==HF_STATE_SHIP) rack_hint=0; return;}
    if (!rack_hint || !world_pose || !alive) return;
    service_time+=dt;
    if (service_time<1.f) return;
    service_time=0;
    const HfApi* api=HF_API(mod);
    HfHealthManager* manager=hf_global_HealthManager(mod);
    struct {uintptr_t descriptors, pad, records, ext;} arrays;
    uint32_t count=0;
    if (!manager || api->read((uintptr_t)&manager->count,&count,4) || count>65536 ||
        api->read((uintptr_t)&manager->descriptors,&arrays,sizeof arrays) ||
        !arrays.descriptors || !arrays.records || !arrays.ext) return;
    float stations[32][3]; unsigned station_count=0, vehicle_count=0;
    ServiceTarget targets[64];
    for (uint32_t start=0;start<count;start+=64) {
        uintptr_t pointers[64];
        unsigned batch=count-start<64 ? count-start : 64;
        if (api->read(arrays.descriptors+8ull*start,pointers,batch*8)) continue;
        for (unsigned k=0;k<batch;k++) {
            ServiceEntity d;
            if (!pointers[k] || api->read(pointers[k],&d,sizeof d)) continue;
            int station=d.resource_id==rack;
            if (!station && (!(d.authority&1) || !supported_vehicle(d.resource_id))) continue;
            uint32_t unit=0;
            if (!exolab_entity_unit(mod,d.entity,d.resource_id,&unit) || !alive(unit)) continue;
            uintptr_t rec=arrays.records+0x1b8ull*(start+k);
            uint32_t life; int hp;
            if (api->read(rec+0x19c,&life,4) || life || api->read(rec+0x14,&hp,4) || hp<=0) continue;
            const float* pose=world_pose(unit,0);
            if (!pose) continue;
            if (station) {
                if (station_count<32) {
                    for (unsigned j=0;j<3;j++) stations[station_count][j]=pose[12+j];
                    ++station_count;
                }
            } else if (vehicle_count<64) {
                ServiceTarget* t=&targets[vehicle_count];
                if (api->read(arrays.ext+0x1cull*(start+k)+0x14,&t->maximum,4)) continue;
                t->entity=d.entity; t->unit=unit; t->hp=hp; t->record=rec;
                for (unsigned j=0;j<3;j++) t->xyz[j]=pose[12+j];
                ++vehicle_count;
            }
        }
    }
    static unsigned diagnostics;
    int report=(diagnostics++%10u)==0;
    if (report) api->log(mod,LOG "SERVICE SCAN racks=%u vehicles=%u",station_count,vehicle_count);
    if (!station_count || !vehicle_count) return;
    HfMountManager* mounts=hf_global_MountManager(mod);
    HfWeaponMagazines* magazines=hf_global_WeaponMagazines(mod);
    HfWeaponManager* weapons=hf_global_WeaponManager(mod);
    for (unsigned i=0;i<vehicle_count;i++) {
        ServiceTarget* t=&targets[i];
        for (unsigned j=0;j<station_count;j++) {
            if (!within_reach(t->xyz,stations[j])) continue;
            if (report) api->log(mod,LOG "SERVICE IN RANGE vehicle=%u hull=%d/%d mount_manager=%d magazine_manager=%d weapons=%d",t->entity,t->hp,t->maximum,!!mounts,!!magazines,!!weapons);
            if (heal_vehicle && t->hp<t->maximum) {
                heal_vehicle(manager,t->entity,0.05f);
                exolab_coop_resupply(mod,t->entity);
                int after;
                if (!api->read(t->record+0x14,&after,4))
                    api->log(mod,LOG "REPAIR vehicle=%u hull=%d->%d max=%d",t->entity,t->hp,after,t->maximum);
            }
            service_guns(mod,t->entity,t->unit,mounts,magazines,weapons,0,NULL,1,0);
            break;
        }
    }
}




