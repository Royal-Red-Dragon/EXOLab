#include "../../exolab_rrp.c"

#include <assert.h>
#include <stdio.h>
#include <string.h>

struct HfMod { const HfApi *api; };
enum { HULL=10, LASER=11, ARM=12, CHIN=13, SHOULDER_GUN=14, TURRET=15, CANNON=16 };
static ServiceEntity entities[32];
static int ammo[32],capacity[32];
static uint32_t mount_slots[2][6];
static uint32_t mount_map[32][2],ammo_map[32][2];
static HfMountManager mounts;
static HfWeaponMagazines magazines;
static HfWeaponRoundsManager tank_rounds;
static HfWeaponRounds tank_feed={.spare_rounds=40,.rounds_from_supply=10};
static HfWeaponMagazine hmg_magazine={.max_magazines=5,.magazines_from_supply=1};
static uintptr_t tank_owners[1],magazine_owners[32];
static uint32_t tank_live[1][5],magazine_live[32][3];

static int read_memory(uintptr_t source,void *out,size_t size)
{
    memcpy(out,(const void*)source,size);
    return 0;
}

static void noop_log(HfMod *mod,const char *text,...){(void)mod;(void)text;}
static uint8_t *fetch_entity(uint32_t entity)
{
    return entity<32 && entities[entity].entity ? (uint8_t*)&entities[entity] : NULL;
}
static int rounds(void *manager,uint32_t entity){(void)manager;return ammo[entity];}
static int max_rounds(void *manager,uint32_t entity){(void)manager;return capacity[entity];}
static void refill(void *manager,uint32_t entity,int count){(void)manager;ammo[entity]+=count;}
static void *tank_record(void *owner){return owner==&entities[CANNON]?&tank_feed:NULL;}
static void *hmg_record(void *owner){return owner==&entities[ARM]?&hmg_magazine:NULL;}
static void refill_stock_rounds(uint64_t unused,uint32_t gun,float scale){
    (void)unused;
    assert(gun==CANNON);
    tank_live[0][0]+=(unsigned)(scale*tank_feed.rounds_from_supply);
}
static void refill_stock_magazine(uint64_t unused,uint32_t gun,float scale){
    (void)unused;
    assert(gun==ARM);
    magazine_live[ARM][0]+=(unsigned)(scale*hmg_magazine.magazines_from_supply);
}
static uintptr_t lookup_global(HfMod *mod,const char *name)
{
    static HfMountManager *mounts_ptr=&mounts;
    (void)mod;
    static HfWeaponRoundsManager *rounds_ptr=&tank_rounds;
    if(!strcmp(name,"MountManager"))return (uintptr_t)&mounts_ptr;
    if(!strcmp(name,"WeaponRoundsManager"))return (uintptr_t)&rounds_ptr;
    return 0;
}

unsigned exolab_chassis_frame(uint64_t resource){return resource==77?EXOLAB_ASSAULT_FRAME:0;}
MlPassiveRule ml_runtime_passives(uint32_t entity,uint32_t unit)
{(void)entity;(void)unit;return (MlPassiveRule){.resupply_mul=1.f};}
int exolab_crate_ammo_arm(uint64_t resource,unsigned side){(void)side;return resource!=LASER;}
void exolab_turret_resupplied(HfMod *mod,uint32_t gun,int32_t rounds)
{(void)mod;(void)gun;(void)rounds;}
void exolab_coop_resupply(HfMod *mod,uint32_t entity){(void)mod;(void)entity;}
uint64_t exolab_frv_chin_resource(void){return CHIN;}
uint64_t exolab_auto_turret_resource(void){return SHOULDER_GUN;}
uint64_t exolab_aux_turret_resource(void){return 0;}
int exolab_crate_item_name(HfMod *mod,uint32_t entity,const char *slot,char *out,uint32_t cap)
{
    (void)mod;(void)entity;(void)cap;
    if(!strcmp(slot,"weapon.right_arm"))strcpy(out,"Autocannon");
    else if(!strcmp(slot,"utility.1"))strcpy(out,"M-103 Auto-Defense Turret");
    else if(!strcmp(slot,"utility.2"))strcpy(out,"Smoke Launcher");
    else return 0;
    return 1;
}
int exolab_howitzer_reserve(HfMod *mod,uint32_t entity,unsigned *reserve,unsigned *cap)
{(void)mod;(void)entity;(void)reserve;(void)cap;return 0;}
int exolab_flak_reserve(HfMod *mod,uint32_t entity,unsigned *reserve,unsigned *cap)
{(void)mod;(void)entity;(void)reserve;(void)cap;return 0;}
int exolab_howitzer_restock(HfMod *mod,uint32_t entity,unsigned rounds)
{(void)mod;(void)entity;(void)rounds;return 0;}
int exolab_flak_restock(HfMod *mod,uint32_t entity,unsigned rounds)
{(void)mod;(void)entity;(void)rounds;return 0;}

static void setup_map(void *parent,void *entries)
{
    const struct {void *entries;uint32_t capacity,empty,multiplier;} map={entries,32,0,1};
    memcpy((uint8_t*)parent+0x20,&map,20);
}
int main(void)
{
    const HfApi api={.size=sizeof api,.read=read_memory,.log=noop_log,.global=lookup_global};
    HfMod mod={&api};
    carry_api=&api;
    descriptor=fetch_entity;
    magazine_rounds=rounds;
    magazine_capacity=max_rounds;
    add_rounds=refill;
    mounts.records=mount_slots;
    setup_map(&mounts,mount_map);
    setup_map(&magazines,ammo_map);
    mount_map[HULL][0]=HULL;
    mount_map[TURRET][0]=TURRET;
    mount_map[TURRET][1]=1;
    const ServiceTarget target={.entity=HULL,.unit=100};
    entities[HULL]=(ServiceEntity){.entity=HULL,.unit=100,.resource_id=77,.authority=1};
    for(unsigned id=LASER;id<=CANNON;++id){
        entities[id]=(ServiceEntity){.entity=id,.resource_id=id,.authority=1};
        ammo_map[id][0]=id;
        ammo_map[id][1]=id;
        ammo[id]=20;
        capacity[id]=100;
    }
    mount_slots[0][0]=LASER;
    mount_slots[0][1]=ARM;
    mount_slots[0][2]=CHIN;
    mount_slots[0][3]=SHOULDER_GUN;
    uint8_t preview[CRATE_POOLS];
    memset(preview,255,sizeof preview);
    HfWeaponManager *weapons=(HfWeaponManager*)1;
    assert(service_guns(&mod,HULL,100,&mounts,&magazines,weapons,1,preview,0,0)==0);
    assert(preview[0]==255 && preview[1]==20 && preview[2]==20 && preview[3]==20);
    assert(ammo[LASER]==20 && ammo[ARM]==20 && ammo[CHIN]==20);
    preview[6]=40;
    CrateHud hud=carry_prompt(&mod,target,preview);
    assert(hud.visible && hud.needs && hud.count==4);
    assert(!strcmp(hud.rows[0].item,"Autocannon"));
    assert(!strcmp(hud.rows[1].position,"CHIN GUN"));
    assert(!strcmp(hud.rows[2].item,"M-103 Auto-Defense Turret"));
    assert(!strcmp(hud.rows[3].item,"Smoke Launcher"));
    preview[1]=preview[2]=preview[3]=preview[6]=100;
    hud=carry_prompt(&mod,target,preview);
    assert(hud.visible && !hud.needs && !hud.count);

    entities[SHOULDER_GUN].authority=0;
    assert(service_guns(&mod,HULL,100,&mounts,&magazines,weapons,1,NULL,0,1)==1);
    assert(ammo[SHOULDER_GUN]==20);
    assert(service_guns(&mod,HULL,100,&mounts,&magazines,weapons,1,NULL,1,0)==2);
    assert(ammo[LASER]==20 && ammo[ARM]==45 && ammo[CHIN]==30 && ammo[SHOULDER_GUN]==20);

    entities[HULL].resource_id=HF_ENTITY_TD220_BASTION_MK_XVI;
    memset(mount_slots,0,sizeof mount_slots);
    mount_slots[0][0]=TURRET;
    mount_slots[1][0]=CANNON;
    ammo_map[TURRET][0]=0;
    assert(service_guns(&mod,HULL,100,&mounts,&magazines,weapons,1,NULL,1,0)==1);
    assert(ammo[CANNON]==45);
    stock_rounds_record=tank_record;
    stock_rounds_refill=refill_stock_rounds;
    tank_rounds.count=1;
    tank_rounds.descriptors=tank_owners;
    tank_rounds.live=tank_live;
    tank_owners[0]=(uintptr_t)&entities[CANNON];
    tank_live[0][0]=15;
    ammo[CANNON]=100;
    memset(preview,255,sizeof preview);
    assert(service_guns(&mod,HULL,100,&mounts,&magazines,weapons,1,preview,0,0)==0);
    assert(preview[1]==37);
    assert(service_guns(&mod,HULL,100,&mounts,&magazines,weapons,1,NULL,1,0)==1);
    assert(ammo[CANNON]==100 && tank_live[0][0]==25);

    gunner_frv=123456u;
    entities[HULL].resource_id=gunner_frv;
    mount_slots[0][0]=ARM;
    stock_magazine_record=hmg_record;
    stock_magazine_refill=refill_stock_magazine;
    magazines.descriptors=magazine_owners;
    magazines.live=magazine_live;
    magazine_owners[ARM]=(uintptr_t)&entities[ARM];
    magazine_live[ARM][0]=1;
    assert(service_guns(&mod,HULL,100,&mounts,&magazines,weapons,1,NULL,1,0)==2);
    assert(ammo[ARM]==100 && magazine_live[ARM][0]==5);
    puts("Vehicle crates: ammo preview, depleted rows, chin gun, charge utility, authority, mounted stock turret and native reserves passed.");
    return 0;
}


int exolab_game_hud_hidden(void){return 0;}
void exolab_crate_audio_diagnostics(HfMod *mod,float dt){(void)mod;(void)dt;}
void exolab_crate_audio_tick(HfMod *mod,uint32_t unit,float dt){(void)mod;(void)unit;(void)dt;}
void exolab_crate_audio_complete(HfMod *mod,uint32_t unit){(void)mod;(void)unit;}
uint32_t exolab_local_helldiver_avatar(void){return 0;}
uint32_t exolab_helldiver_avatar_for_peer(uint64_t peer){(void)peer;return 0;}
int exolab_entity_unit(HfMod *mod,uint32_t entity,uint64_t resource,uint32_t *unit)
{(void)mod;(void)entity;(void)resource;(void)unit;return 0;}
unsigned exolab_crate_refill_utilities(HfMod *mod,uint32_t entity,uint32_t unit)
{(void)mod;(void)entity;(void)unit;return 0;}
void exolab_crate_utility_ammo(HfMod *mod,uint32_t entity,uint32_t unit,uint8_t ammo[2])
{(void)mod;(void)entity;(void)unit;(void)ammo;}
