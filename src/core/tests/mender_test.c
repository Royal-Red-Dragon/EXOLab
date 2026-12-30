
#include "../../exolab_mender.c"
/* Wrench registration and panel behavior run in dedicated tests. */
const char *exolab_wrench_name(uint32_t n){return "test";}
uint32_t exolab_deployment_selection_category(void){return 1;}
unsigned exolab_wrench_zones(HfMod*m,uint32_t id,unsigned slot,MwLine*l){return 0;}
int exolab_wrench_hooks(void){return 1;}

unsigned exolab_chassis_frame(uint64_t resource){return resource==UINT64_C(0x8011)?EXOLAB_SCOUT_FRAME:0;}
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct HfMod {const HfApi *api;};
static HfDamageInfo damage;
static HfBeamWeapon donor_weapon,own_weapon;
static HfBeamSettings original_beam,private_beam;
static MenderEntity target,player,sidearm;
static HfMount gunner_mount={.slot2_entity=UINT64_C(0x085c1edb038ec24e)};
static HfVehicleMotion gunner_motion;
static int aim_fixture,seen_screen;
static HfHealthManager health;
static HfHealthManager *health_object=&health;

uint32_t exolab_local_helldiver_avatar(void){return player.entity;}
uintptr_t exolab_unit_entry(const HfApi *api,uintptr_t exe,size_t size,uintptr_t table,unsigned offset,unsigned rva)
{(void)api;(void)exe;(void)size;(void)table;(void)offset;(void)rva;return 0;}
int exolab_game_hud_hidden(void){return 0;}
int exolab_component_index(const HfApi *api,uintptr_t map,uint32_t entity,uint32_t *index)
{return health_index(api,map,entity,index);}
int exolab_utility_camera(HfMod *mod,float camera[16],float *focal)
{(void)mod;memset(camera,0,16*sizeof(*camera));*focal=1.f;return aim_fixture;}
int exolab_reticle_hit_unit(HfMod *mod,const float origin[3],const float direction[3],float range,
                          const uint32_t ignore[5],float point[3],float *distance,uint32_t *hit)
{
    (void)mod;(void)origin;(void)direction;(void)range;(void)point;
    assert(ignore[0]==player.unit && ignore[1]==sidearm.unit);
    *distance=4.f;*hit=aim_fixture==1?target.unit:123;
    return 1;
}
static void show_screen(HfMod *mod,int id,int open)
{(void)mod;assert(id==7);seen_screen=open;}
static uintptr_t global_object(HfMod *mod,const char *name){
    (void)mod;
    return !strcmp(name,"HealthManager")?(uintptr_t)&health_object:0;
}
static uint32_t mock_game_state(HfMod *mod){(void)mod;return HF_STATE_MISSION;}
static uintptr_t descriptor_list[1];
static uint8_t health_record[0x1b8],health_ext[0x1c];
static unsigned heals;
static uint32_t health_map[32][2];
static int read_memory(uintptr_t source,void *out,size_t size){
    memcpy(out,(void*)source,size);return 0;
}
static int write_memory(uintptr_t target,const void *value,size_t size){
    memcpy((void*)target,value,size);return 0;
}
static void log_noop(HfMod *mod,const char *format,...){(void)mod;(void)format;}
static uint64_t item(uint32_t id){return id==31?1234:0;}
static uintptr_t damage_row(uint32_t id){return id==700?(uintptr_t)&damage:0;}
static uintptr_t beam_row(uint32_t id){return id==40?(uintptr_t)&private_beam:0;}
static uintptr_t no_stratagem(uint32_t id){(void)id;return 0;}
static void *beam_info(uint32_t type){return type==17?&original_beam:NULL;}
static void *record(HfMod *mod,HfRef id,const char *component,uint32_t layout,uint32_t size){
    (void)mod;(void)layout;(void)size;
    if(id==UINT64_C(0x8012)){
        if(size==sizeof gunner_mount)return &gunner_mount;
        if(size==sizeof gunner_motion)return &gunner_motion;
    }
    if(strcmp(component,"BeamWeaponComponentData"))return NULL;
    return id==HF_ENTITY_LAS7_DAGGER?&donor_weapon:id==1234?&own_weapon:NULL;
}
static uint8_t *describe(uint32_t id){
    if(id==target.entity)return (uint8_t*)&target;
    if(id && id==player.entity)return (uint8_t*)&player;
    if(id && id==sidearm.entity)return (uint8_t*)&sidearm;
    return NULL;
}
static void heal(void *manager,uint32_t id,float fraction){
    assert(manager==&health && id==target.entity && fraction==.03f);heals++;
}
static void hit_init(uint64_t a,void *hit,uint32_t kind,uint32_t r9,uint64_t s5,void *source,uint64_t who){
    (void)a;(void)kind;(void)r9;(void)s5;(void)source;(void)who;
    memcpy((uint8_t*)hit+0x20,&target.entity,4);
}
int main(void)
{
    const HfApi api={.size=sizeof api,.game_state=mock_game_state,.global=global_object,.read=read_memory,.write=write_memory,.log=log_noop,.weapon_entity=item,
        .damage_row=damage_row,.beam_row=beam_row,.record=record,.stratagem_row=no_stratagem,.screen_show=show_screen};
    HfMod mod={&api};
    mender_mod=&mod;
    mender_item=31; mender_beam=40; mender_damage=700;
    get_beam=beam_info; original_hit=hit_init; add_health=heal; get_entity=describe;
    const uint32_t donor=17,own=40;
    memcpy(&donor_weapon,&donor,4);
    memcpy(&own_weapon,&own,4);
    damage=(HfDamageInfo){.id=700,.standard_damage=3,.durable_damage=2,.armor_penetration={2,2,2,0},
                         .status_1_type=HF_STATUS_FIRE_PANIC,.status_2_type=HF_STATUS_FIRE,
                         .status_2_strength=.5f,.stagger=4};
    original_beam=(HfBeamSettings){.length=200.f,.damage=HF_DAMAGE_LAS7_DAGGER_BEAM};
    private_beam=(HfBeamSettings){.damage=700};
    mender_arm(&mod,HF_EVENT_ENTITIES_READY,NULL);
    assert(mender_ready && private_beam.length==10.f && private_beam.damage==700);
    assert(!damage.standard_damage && !damage.durable_damage && !damage.stagger);
    assert(damage.armor_penetration[0]==2 && damage.status_1_type==HF_STATUS_FIRE &&
           damage.status_1_strength==.5f && !damage.status_2_type && !damage.status_3_type && !damage.status_4_type);
    mender_arm(&mod,HF_EVENT_ENTITIES_READY,NULL);
    assert(mender_ready && private_beam.length==10.f && damage.status_1_strength==.5f);
    damage.status_1_type=0;
    mender_arm(&mod,HF_EVENT_ENTITIES_READY,NULL);
    assert(damage.status_1_type==HF_STATUS_FIRE && damage.status_1_strength==1.f);
    assert(original_beam.length==200.f && original_beam.damage==HF_DAMAGE_LAS7_DAGGER_BEAM);

    target=(MenderEntity){.resource=HF_ENTITY_TD220_BASTION_MK_XVI,.entity=71,.unit=34,.authority=1};
    uint8_t shot[0x30]={0},hit[0x120]={0};
    mender_hit(0,hit,3,0,0,shot,0);
    assert(!pending[71%MENDER_TARGETS]);
    memcpy(shot+0x24,&mender_damage,4);
    for(int i=0;i<15;i++)mender_hit(0,hit,3,0,0,shot,0);
    unsigned contacts=0;
    for(unsigned i=0;i<MENDER_TARGETS;i++)if(pending[i])contacts++;
    assert(contacts==1 && pending[71%MENDER_TARGETS]==71);

    const struct {uintptr_t entries;uint32_t capacity,empty,multiplier;} map={(uintptr_t)health_map,32,0,1};
    memcpy((uint8_t*)&health+0x1030,&map,20);
    health_map[71%32][0]=71;
    health.count=1;health.descriptors=descriptor_list;health.records=health_record;
    descriptor_list[0]=(uintptr_t)&target;
    const int32_t hp=200,max=500;
    memcpy(health_record+0x14,&hp,4);
    memcpy(health_ext+0x14,&max,4);
    health.ext=health_ext;
    assert(mender_target_percent(&mod,&health,target.unit,NULL,NULL,0.f)==41);
    assert(mender_target_percent(&mod,&health,123,NULL,NULL,0.f)==0);
    repair_target(&mod,&health,71,0);
    assert(heals==1);
    target.authority=0;
    repair_target(&mod,&health,71,0);
    assert(heals==1);
    target.authority=1;
    target.resource=HF_ENTITY_LAS7_DAGGER;
    repair_target(&mod,&health,71,0);
    assert(heals==1);
    target.resource=HF_ENTITY_EXO51_LUMBERER_EXOSUIT;
    health_record[0x19c]=2;
    assert(mender_target_percent(&mod,&health,target.unit,NULL,NULL,0.f)==0);
    repair_target(&mod,&health,71,0);
    assert(heals==1);
    health_record[0x19c]=0;
    for(unsigned i=0;i<3;i++){
        mender_tick(&mod,.25f,NULL);
        assert(heals==1);
    }
    mender_tick(&mod,.25f,NULL);
    assert(heals==2);
    mender_tick(&mod,.25f,NULL);
    assert(heals==2);
    target.resource=UINT64_C(0x8011);
    repair_target(&mod,&health,71,0);
    assert(heals==3);
    mender_screen=7;
    player=(MenderEntity){.entity=83,.unit=35};
    sidearm=(MenderEntity){.entity=84,.unit=36,.resource=1234};
    const HfWeaponEvent held={.avatar=83,.entity=84,.selection=2};
    mender_weapon(&mod,&held,NULL);
    aim_fixture=1;
    mender_aim_tick(&mod,1,.25f);
    assert(seen_screen && mender_hud==41);
    aim_fixture=2;
    mender_aim_tick(&mod,1,.25f);
    assert(!seen_screen && !mender_hud);
    target.resource=UINT64_C(0x8012);
    assert(!gunner_frv && !supported_vehicle(target.resource));
    aim_fixture=1;
    mender_aim_tick(&mod,1,.25f);
    assert(gunner_frv==target.resource && seen_screen && mender_hud==41);
    repair_target(&mod,&health,target.entity,0);
    assert(heals==4);
    puts("Mender: private damage/range, source filtering, deduplication, authority, target HUD, Gunner FRV discovery, and dead-target checks passed.");
    return 0;
}



// Stub for the core module in isolated repair tests.
void exolab_precision_sample(HfMod *mod,void *hit,void *source,uint32_t damage){
 (void)mod;(void)hit;(void)source;(void)damage;
}
