
#include <stdint.h>
#include "core/sdk/hellforge_mod.h"
#include "core/sdk/hellforge_globals.h"
#include "core/ml_player_deploy.h"
#include "exolab_service_vehicles.h"

#define MENDER_ROOT "somethinglurks/exolab/mender/"
#define MENDER_RANGE 10.f
#define MENDER_STEP 1.f
#define MENDER_HEAL .03f
#define MENDER_TARGETS 32

typedef struct MenderEntity {
    uint64_t resource;
    uint32_t entity, unit, network, authority;
} MenderEntity;

static HfMod *mender_mod;
static uint32_t mender_item, mender_beam, mender_damage, mender_ready;
#include "core/ml_precision_targets.h"
static HfFn_InitHitInfo original_hit;
static HfFn_HealthZoneOfNode original_zone;
static _Thread_local PrecisionTrace *active_trace;
PrecisionTrace exolab_precision_trace(void){
 return active_trace?*active_trace:(PrecisionTrace){0};
}
static void *precision_zone_hook(uint64_t arg,void *settings,uint32_t node){
 void *zone=original_zone(arg,settings,node);
 precision_observe(active_trace,(uintptr_t)settings,(uintptr_t)zone);
 return zone;
}
static HfFn_EntityDescriptor get_entity;
static HfFn_AddHealthFraction add_health;
static HfFn_BeamInfoOf get_beam;
static HfFn_UnitWorldPose mender_pose;
static uint32_t mender_screen, mender_hud;
static uint32_t mender_weapon_avatar,mender_weapon_entity,mender_weapon_seen;
static unsigned mender_trace;
static float mender_aim_wait;

uint32_t exolab_local_helldiver_avatar(void);
uintptr_t exolab_unit_entry(const HfApi *,uintptr_t,size_t,uintptr_t,unsigned,unsigned);
int exolab_game_hud_hidden(void);
int exolab_component_index(const HfApi *,uintptr_t,uint32_t,uint32_t *);
int exolab_utility_camera(HfMod *,float[16],float *);
int exolab_reticle_hit_unit(HfMod *,const float[3],const float[3],float,const uint32_t[5],float[3],float *,uint32_t *);
static uint32_t pending[MENDER_TARGETS];
static float pulse_elapsed;
static unsigned first_repair_logged;

static int health_index(const HfApi *api, uintptr_t address, uint32_t entity, uint32_t *index)
{
    struct {uintptr_t entries; uint32_t capacity, empty, multiplier;} map;
    if(api->read(address,&map,20) || !map.entries || !map.capacity ||
       map.capacity>1048576u || entity==map.empty)
        return 0;
    uint32_t slot=(entity*map.multiplier)%map.capacity;
    for(uint32_t i=0;i<map.capacity && i<4096;i++){
        uint32_t row[2];
        if(api->read(map.entries+8ull*slot,row,sizeof row) || row[0]==map.empty)
            return 0;
        if(row[0]==entity){
            *index=row[1];
            return row[1]<map.capacity;
        }
        if(++slot==map.capacity)slot=0;
    }
    return 0;
}

#include "monkey_wrench.h"
#include "wrench_panel.h"
static void queue_contact(uint32_t target,uint32_t *queue)
{
    if(!target || target==UINT32_MAX)return;
    const unsigned start=target%MENDER_TARGETS;
    for(unsigned i=0;i<MENDER_TARGETS;i++){
        uint32_t empty=0;
        uint32_t *slot=&queue[(start+i)%MENDER_TARGETS];
        if(__atomic_compare_exchange_n(slot,&empty,target,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)
           || empty==target)return;
    }
}

void exolab_precision_sample(HfMod *,void *,void *,uint32_t);
static void mender_hit(uint64_t rcx, void *hit, uint32_t kind, uint32_t r9,
                       uint64_t s5, void *source, uint64_t s7)
{
    PrecisionTrace trace={0},*outer=active_trace;
    active_trace=kind==0?&trace:NULL;
    original_hit(rcx,hit,kind,r9,s5,source,s7);
    const HfApi *api=HF_API(mender_mod);
    uint32_t damage=0,target=0;
    int valid=hit && source && !api->read((uintptr_t)source+0x24,&damage,sizeof damage);
    if(valid && kind==0)exolab_precision_sample(mender_mod,hit,source,damage);
    active_trace=outer;
    if(!valid)return;
    if((damage==mender_damage || damage==mw_damage) &&
       !api->read((uintptr_t)hit+0x20,&target,sizeof target))
    {
        if(damage==mender_damage && __atomic_load_n(&mender_ready,__ATOMIC_ACQUIRE))queue_contact(target,pending);
        if(damage==mw_damage && __atomic_load_n(&mw_ready,__ATOMIC_ACQUIRE))queue_contact(target,mw_pending);
    }
}

static void repair_target(HfMod *mod, HfHealthManager *health,uint32_t target,int wrench)
{
    const HfApi *api=HF_API(mod);
    const uint8_t *raw=get_entity(target);
    MenderEntity info;
    if(!raw || api->read((uintptr_t)raw,&info,sizeof info) ||
       info.entity!=target || !info.unit || !(info.authority&1u) || !service_supported_resource(mod,info.resource))
        return;

    uint32_t index,count,life;
    uintptr_t owners,records,owner;
    int32_t hp;
    if(!health_index(api,(uintptr_t)health+0x1030,target,&index) ||
       api->read((uintptr_t)&health->count,&count,sizeof count) || index>=count ||
       api->read((uintptr_t)&health->descriptors,&owners,sizeof owners) || !owners ||
       api->read(owners+8ull*index,&owner,sizeof owner) || owner!=(uintptr_t)raw ||
       api->read((uintptr_t)&health->records,&records,sizeof records) || !records)
        return;
    const uintptr_t row=records+0x1b8ull*index;
    if(api->read(row+0x19c,&life,sizeof life) || life ||
       api->read(row+0x14,&hp,sizeof hp) || hp<=0)
        return;
    add_health(health,target,wrench?MW_HEAL:MENDER_HEAL);
    if(wrench){
        if(!mw_logged){mw_logged=1;api->log(mod,"EXOLAB WRENCH: first authorized repair entity=%u",target);}
        return;
    }
    if(!first_repair_logged){
        first_repair_logged=1;
        api->log(mod,"EXOLAB MENDER: first vehicle repair pulse entity=%u resource=%016llx",
                 target,(unsigned long long)info.resource);
    }
}

static void mender_weapon(HfMod *mod,const HfWeaponEvent *event,void *user)
{
    (void)user;
    const HfApi *api=HF_API(mod);
    const uint64_t resource=api->weapon_entity(mender_item);
    const uint8_t *entry=get_entity && event->entity && event->entity!=UINT32_MAX?get_entity(event->entity):NULL;
    MenderEntity held;
    if(mw_gun && event->resource==mw_gun)
        api->log(mod,"EXOLAB WRENCH: held weapon event gun=%u avatar=%u",event->entity,event->avatar);
    mender_weapon_seen=1;
    mender_weapon_avatar=event->avatar;
    mender_weapon_entity=resource && (event->resource==resource || (mw_gun && event->resource==mw_gun) ||
        (entry && !api->read((uintptr_t)entry,&held,sizeof held) &&
         held.entity==event->entity && (held.resource==resource || held.resource==mw_gun)))?event->entity:0;
}

static uint32_t mender_held_unit(HfMod *mod,uint32_t avatar)
{
    const HfApi *api=HF_API(mod);
    MenderEntity held;
    const HfWielderManager *wielders=hf_global_WielderManager(mod);
    uintptr_t slots=0;
    uint32_t index,item=0;
    if(!avatar || !api->weapon_entity)return 0;
    const uint64_t resource=api->weapon_entity(mender_item);
    if(!resource)return 0;
    if(wielders && exolab_component_index(api,(uintptr_t)wielders+0x30,avatar,&index) &&
       !api->read((uintptr_t)&wielders->slots,&slots,sizeof slots) && slots &&
       !api->read(slots+0x1d0ull*index,&item,sizeof item)){
        if(!item || item==UINT32_MAX)return 0;
        const uint8_t *entry=get_entity(item);
        if(entry && !api->read((uintptr_t)entry,&held,sizeof held) && held.entity==item)
            {mw_aim=mw_gun && held.resource==mw_gun;return (mw_aim || held.resource==resource)?held.unit:0;}
    }
    if(!mender_weapon_seen || mender_weapon_avatar!=avatar || !mender_weapon_entity)return 0;
    const uint8_t *entry=get_entity(mender_weapon_entity);
    if(entry && !api->read((uintptr_t)entry,&held,sizeof held) &&
       held.entity==mender_weapon_entity){mw_aim=mw_gun && held.resource==mw_gun;return (mw_aim || held.resource==resource)?held.unit:0;}
    return 0;
}

static void mender_resolve_pose(HfMod *mod)
{
    if(mender_pose)return;
    const HfApi *api=HF_API(mod);
    size_t size=0;
    const uintptr_t exe=api->module_base?api->module_base("helldivers2.exe",&size):0;
    if(exe && size>=0x27c8f10u+0x98u)
        mender_pose=(HfFn_UnitWorldPose)exolab_unit_entry(api,exe,size,exe+0x27c8f10u,0x90,0x1fd220);
}

static int mender_mount_hit(HfMod *mod,uint32_t entity,uint32_t hit)
{
    const HfApi *api=HF_API(mod);
    const HfMountManager *mounts=hf_global_MountManager(mod);
    uintptr_t records=0;
    uint32_t index,children[5];
    if(!mounts || !exolab_component_index(api,(uintptr_t)mounts+0x20,entity,&index) ||
       api->read((uintptr_t)&mounts->records,&records,sizeof records) || !records ||
       api->read(records+24ull*index,children,sizeof children))return 0;
    for(unsigned i=0;i<5;i++){
        MenderEntity child;
        if(!children[i] || children[i]==UINT32_MAX)continue;
        const uint8_t *entry=get_entity(children[i]);
        if(entry && !api->read((uintptr_t)entry,&child,sizeof child) &&
           child.entity==children[i] && child.unit==hit)return 1;
    }
    return 0;
}

static uint32_t mender_hull_percent(const HfApi *api,uintptr_t records,uintptr_t ext,uint32_t index)
{
    const uintptr_t row=records+0x1b8ull*index;
    uint32_t life;
    int32_t hp,max;
    if(api->read(row+0x19c,&life,sizeof life) || life ||
       api->read(row+0x14,&hp,sizeof hp) || hp<=0 ||
       api->read(ext+0x1cull*index+0x14,&max,sizeof max) || max<=0 || max>10000000)return 0;
    return (hp>=max?100u:(unsigned)((100ull*hp)/max))+1u;
}

static uint32_t mender_target_percent(HfMod *mod,HfHealthManager *health,uint32_t hit,
                                      const float camera[16],const float *player,float obstruction)
{
    const HfApi *api=HF_API(mod);
    uintptr_t owners=0,records=0,ext=0;
    uint32_t count=0;
    if(!health || (!hit && !camera) || api->read((uintptr_t)&health->count,&count,sizeof count) || count>65536 ||
       api->read((uintptr_t)&health->descriptors,&owners,sizeof owners) || !owners ||
       api->read((uintptr_t)&health->records,&records,sizeof records) || !records ||
       api->read((uintptr_t)&health->ext,&ext,sizeof ext) || !ext)return 0;
    uint32_t guessed=0;
    float nearest=16.f;
    for(uint32_t start=0;start<count;start+=64){
        uintptr_t pointers[64];
        const unsigned batch=count-start<64?count-start:64;
        if(api->read(owners+8ull*start,pointers,batch*sizeof pointers[0]))continue;
        for(unsigned i=0;i<batch;i++){
            MenderEntity target;
            if(!pointers[i] || api->read(pointers[i],&target,sizeof target) ||
               !target.entity || !target.unit)continue;
            if(hit && (target.unit==hit?service_supported_resource(mod,target.resource):
                       supported_vehicle(target.resource) && mender_mount_hit(mod,target.entity,hit)))
                {mw_target=target.entity;return mender_hull_percent(api,records,ext,start+i);}
            if(!camera || !player || !mender_pose)continue;
            const float *pose=mender_pose(target.unit,0);
            if(!pose)continue;
            const float exo=exolab_chassis_frame(target.resource)?1.f:0.f;
            const float center[3]={pose[12],pose[13],pose[14]+(exo?1.65f:1.05f)};
            float dx=center[0]-player[12],dy=center[1]-player[13],dz=center[2]-player[14];
            if(dx*dx+dy*dy+dz*dz>(MENDER_RANGE+1.f)*(MENDER_RANGE+1.f))continue;
            dx=center[0]-camera[12];dy=center[1]-camera[13];dz=center[2]-camera[14];
            const float along=dx*camera[4]+dy*camera[5]+dz*camera[6];
            if(along<=0.f || along>=nearest || along>=obstruction)continue;
            const float away=dx*dx+dy*dy+dz*dz-along*along;
            if(away>(exo?1.10f:1.45f) || !service_supported_resource(mod,target.resource))continue;
            const uint32_t hull=mender_hull_percent(api,records,ext,start+i);
            if(hull){nearest=along;guessed=hull;mw_target=target.entity;}
        }
    }
    return guessed;
}

static int mender_draw(void *user,const HfDraw *draw,const HfInput *input,float dt)
{
    (void)user;(void)dt;
    if(input && input->closing)return 0;
    const uint32_t hull=__atomic_load_n(&mender_hud,__ATOMIC_ACQUIRE);
    if(!hull || exolab_game_hud_hidden() || !draw || !draw->rect || !draw->text)return 1;
    if((hull&256u) && mw_draw(draw))return 1;
    const unsigned percent=(hull&255u)-1u;
    char label[]="HULL 000%";
    unsigned p=5;
    if(percent==100)label[p++]='1';
    if(percent>=10)label[p++]='0'+percent/10u%10u;
    label[p++]='0'+percent%10u;label[p++]='%';label[p]=0;
    const float x=draw->width*.5f,y=draw->height*.5f+42.f;
    const HfColour ink=HF_RGBA(230,237,239,255), accent=HF_RGBA(103,216,173,255);
    draw->rect(x-69,y-12,x+69,y+27,HF_RGBA(13,19,25,220),HF_RGBA(144,165,175,145),1.f);
    draw->text(x,y,label,15,HF_FACE_TITLE,HF_ALIGN_CENTRE,ink);
    draw->rect(x-57,y+15,x+57,y+20,HF_RGBA(63,76,83,255),0,0);
    if(percent)draw->rect(x-57,y+15,x-57+114.f*percent/100.f,y+20,accent,0,0);
    return 1;
}

static void mender_aim_tick(HfMod *mod,int mission,float dt)
{
    if(!mender_screen || !get_entity)return;
    const HfApi *api=HF_API(mod);
    const int visible=mission && !exolab_game_hud_hidden();
    mender_aim_wait-=dt;
    if(visible && mender_aim_wait>0.f)return;
    mender_aim_wait=.10f;
    uint32_t hud=0;mw_aim=mw_target=0;
    if(!mission){mender_weapon_seen=0;mender_weapon_avatar=mender_weapon_entity=0;mender_trace=0;}
    if(visible){
        const uint32_t local=exolab_local_helldiver_avatar();
        const uint32_t avatar=local?local:mender_weapon_avatar;
        const uint32_t held=mender_held_unit(mod,avatar);
        const uint8_t *entry=held?get_entity(avatar):NULL;
        MenderEntity player;
        float view[16],focal;
        if(entry && !api->read((uintptr_t)entry,&player,sizeof player) &&
           player.entity==avatar && player.unit && exolab_utility_camera(mod,view,&focal)){
            uint32_t hit=0;
            const uint32_t ignore[5]={player.unit,held,0,0,0};
            float point[3],distance=16.f;
            const int ray=exolab_reticle_hit_unit(mod,view+12,view+4,16.f,ignore,point,&distance,&hit);
            mender_resolve_pose(mod);
            const float *live=mender_pose?mender_pose(player.unit,0):NULL;
            if(live && ray>=0){
                float pose[16];
                __builtin_memcpy(pose,live,sizeof pose);
                if(ray==1){
                    const float x=point[0]-pose[12],y=point[1]-pose[13],z=point[2]-pose[14];
                    const float range=MENDER_RANGE+1.f;
                    if(x*x+y*y+z*z>range*range)hit=0;
                }
                hud=mender_target_percent(mod,hf_global_HealthManager(mod),hit,view,pose,distance);
            }else if(ray==1 && hit && distance<=MENDER_RANGE){
                /* A verified close hit can identify the hull while the pose provider is warming up. */
                hud=mender_target_percent(mod,hf_global_HealthManager(mod),hit,NULL,NULL,0.f);
            }
            if(!(mender_trace&1u)){
                api->log(mod,"EXOLAB MENDER HUD: held=%u avatar=%u pose=%d ray=%d hit=%u",
                         held,avatar,live!=NULL,ray,hit);
                mender_trace|=1u;
            }
        }else if((held || mender_weapon_entity) && !(mender_trace&2u)){
            api->log(mod,"EXOLAB MENDER HUD: held=%u avatar=%u aim sample unavailable",held,avatar);
            mender_trace|=2u;
        }
        if(hud && !(mender_trace&4u)){
            api->log(mod,"EXOLAB MENDER HUD: first live hull readout=%u%%",hud-1u);
            mender_trace|=4u;
        }
    }
    if(mw_aim && hud && mw_target){mw_publish(mod,mw_target);hud|=256u;}
    const uint32_t old=__atomic_exchange_n(&mender_hud,hud,__ATOMIC_ACQ_REL);
    if((old!=0)!=(hud!=0))api->screen_show(mod,mender_screen,hud!=0);
}

static void mender_tick(HfMod *mod,float dt,void *user)
{
    (void)user;
    const int mission=HF_API(mod)->game_state(mod)==HF_STATE_MISSION;
    mender_aim_tick(mod,mission,dt);
    if(__atomic_load_n(&mw_ready,__ATOMIC_ACQUIRE)){
        if(mission && dt>0.f && dt<=.3f)mw_elapsed+=dt;
        if(!mission || mw_elapsed>=MW_STEP){
            mw_elapsed=mission?mw_elapsed-MW_STEP:0.f;
            HfHealthManager *manager=mission?hf_global_HealthManager(mod):NULL;
            if(manager)service_resolve_vehicles(mod);
            for(unsigned i=0;i<MENDER_TARGETS;i++){
                uint32_t id=__atomic_exchange_n(mw_pending+i,0,__ATOMIC_ACQ_REL);
                if(id && manager)repair_target(mod,manager,id,1);
            }
        }
    }
    if(!__atomic_load_n(&mender_ready,__ATOMIC_ACQUIRE))return;
    if(mission && dt>0.f && dt<=.3f)pulse_elapsed+=dt;
    if(mission && pulse_elapsed<MENDER_STEP)return;
    pulse_elapsed=0.f;
    if(mission)service_resolve_vehicles(mod);
    HfHealthManager *health=mission?hf_global_HealthManager(mod):NULL;
    uint32_t seen[MENDER_TARGETS];
    unsigned count=0;
    for(unsigned i=0;i<MENDER_TARGETS;i++){
        const uint32_t target=__atomic_exchange_n(&pending[i],0u,__ATOMIC_ACQ_REL);
        if(!target || !health)continue;
        unsigned exists=0;
        for(unsigned j=0;j<count;j++)exists|=seen[j]==target;
        if(exists)continue;
        seen[count++]=target;
        repair_target(mod,health,target,0);
    }
}

static void mender_arm(HfMod *mod,HfEvent event,void *user)
{
    (void)event;(void)user;
    const HfApi *api=HF_API(mod);
    __atomic_store_n(&mender_ready,0u,__ATOMIC_RELEASE);
    const uintptr_t damage=api->damage_row(mender_damage), beam=api->beam_row(mender_beam);
    HfDamageInfo row;
    HfBeamSettings private_beam;
    if(!damage || api->read(damage,&row,sizeof row) || row.id!=mender_damage)
        return;
    /* The private row starts as a Dagger copy. Keep its fire buildup and
       penetration, while clearing direct damage, force and other statuses. */
    const uint32_t statuses[]={row.status_1_type,row.status_2_type,row.status_3_type,row.status_4_type};
    const float strengths[]={row.status_1_strength,row.status_2_strength,row.status_3_strength,row.status_4_strength};
    HfDamageInfo repair={
        .id=mender_damage,
        .armor_penetration={row.armor_penetration[0],row.armor_penetration[1],
                            row.armor_penetration[2],row.armor_penetration[3]},
        .status_1_type=HF_STATUS_FIRE,.status_1_strength=1.f
    };
    for(unsigned i=0;i<sizeof statuses/sizeof statuses[0];i++){
        if(statuses[i]==HF_STATUS_FIRE && strengths[i]>0.f && strengths[i]<=100.f){
            repair.status_1_strength=strengths[i];
            break;
        }
    }
    if(api->write(damage,&repair,sizeof repair))return;
    if(!beam || api->read(beam,&private_beam,sizeof private_beam) ||
       private_beam.damage!=mender_damage)return;

    const HfBeamWeapon *donor=hf_record(mod,HF_ENTITY_LAS7_DAGGER,HfBeamWeapon);
    const uint64_t own_entity=api->weapon_entity(mender_item);
    const HfBeamWeapon *own=own_entity?hf_record(mod,own_entity,HfBeamWeapon):NULL;
    uint32_t donor_type=0,own_type=0;
    if(!donor || !own || own==donor ||
       api->read((uintptr_t)donor,&donor_type,sizeof donor_type) ||
       api->read((uintptr_t)own,&own_type,sizeof own_type) ||
       own_type!=mender_beam || !donor_type || donor_type>=31)
        return;

    const uintptr_t source=get_beam?(uintptr_t)get_beam(donor_type):0;
    HfBeamSettings dagger;
    if(!source || api->read(source,&dagger,sizeof dagger) ||
       dagger.damage!=HF_DAMAGE_LAS7_DAGGER_BEAM || !(dagger.length>0.f && dagger.length<=5000.f))
        return;
    /* Preserve the private row key while restoring the Dagger's beam effects. */
    for(unsigned i=0;i<sizeof dagger._unknown_00;i++)
        dagger._unknown_00[i]=private_beam._unknown_00[i];
    dagger.damage=mender_damage;
    dagger.length=dagger.length<MENDER_RANGE?dagger.length:MENDER_RANGE;
    if(api->write(beam,&dagger,sizeof dagger) || !original_hit || !add_health || !get_entity)
        return;
    const HfLoadoutPackage *package=hf_record(mod,HF_ENTITY_LAS7_DAGGER,HfLoadoutPackage);
    if(package && package->package)api->load_package(mod,package->package);
    service_resolve_vehicles(mod);
    api->log(mod,"EXOLAB MENDER: repair beam ready; Dagger type=%u private=%u range=%.1f m direct_damage=0 fire_strength=%.2f Gunner FRV=%016llx",
             donor_type,mender_beam,(double)dagger.length,(double)repair.status_1_strength,(unsigned long long)gunner_frv);
    __atomic_store_n(&mender_ready,1u,__ATOMIC_RELEASE);
}

static void mender_game_loaded(HfMod *mod,HfEvent event,void *user)
{
    (void)event;(void)user;
    get_entity=hf_fn_EntityDescriptor(mod);
    mender_pose=hf_fn_UnitWorldPose(mod);
    add_health=hf_fn_AddHealthFraction(mod);
    get_beam=hf_fn_BeamInfoOf(mod);
    if(hf_hook_InitHitInfo(mod,mender_hit,&original_hit,0))
        HF_API(mod)->log(mod,"EXOLAB MENDER: hit callback unavailable; repair inactive");
    int zone_status=hf_hook_HealthZoneOfNode(mod,precision_zone_hook,&original_zone,0);
    HF_API(mod)->log(mod,"EXOLAB PRECISION: zone hook status=%d",zone_status);
    mender_arm(mod,event,user);
}

int exolab_mender_init(const HfApi *api,HfMod *mod)
{
    if(!api || !mod || api->version<18)return 1;
    mender_mod=mod;
    const HfDamage damage={sizeof damage,HF_DAMAGE_LAS7_DAGGER_BEAM,MENDER_ROOT "inert_damage",.001f};
    mender_damage=api->add_damage(mod,&damage);
    if(!mender_damage)return 1;
    /* Reserve a laser-beam row before game data is loaded. The actual Dagger
       row is copied once both its weapon component and beam table are ready. */
    const HfBeam beam={.size=sizeof beam,.base=HF_WEAPON_BEAM_LAS5_SCYTHE,
                       .name=MENDER_ROOT "repair_beam",.damage=mender_damage,.length=MENDER_RANGE};
    mender_beam=api->add_beam(mod,&beam);
    if(!mender_beam)return 1;
    const HfWeapon weapon={
        .size=sizeof weapon,.base=HF_ITEM_LAS7_DAGGER,.unit=MENDER_ROOT "sidearm",
        .designation="R/LAS-22",.name="Mender",.beam=mender_beam,
        .description="A 10 m maintenance laser that ignites targets and patches player vehicles at up to 3 percent of maximum health per second.",
    };
    mender_item=api->add_weapon(mod,&weapon);
    if(!mender_item)return 1;
    const HfScreen target_hud={.size=sizeof target_hud,.name="EXOLab Mender Target",.draw=mender_draw};
    mender_screen=api->add_screen(mod,&target_hud);
    if(!mender_screen)api->log(mod,"EXOLAB MENDER HUD: screen registration failed");
    if(hf_on_weapon(mod,mender_weapon,NULL,0))
        api->log(mod,"EXOLAB MENDER HUD: held-weapon event unavailable; using live inventory");
    if(hf_on_game_loaded(mod,mender_game_loaded,NULL) ||
       api->on(mod,HF_EVENT_ENTITIES_READY,mender_arm,NULL) ||
       hf_on_projectiles_ready(mod,mender_arm,NULL) ||
       hf_on_game_thread(mod,mender_tick,NULL))
        return 1;
    if(mw_register(mod))api->log(mod,"EXOLAB WRENCH: registration failed");
    api->log(mod,"EXOLAB MENDER: Mender sidearm registered as %08x",mender_item);
    return 0;
}


