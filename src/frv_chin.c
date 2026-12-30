#include "hellforge_mod.h"
#include "core/ml_frv_chin.h"
#include "frv_aim.h"
#include <string.h>

#define FRV_HMG UINT64_C(0x085c1edb038ec24e)
#define SENTRY_CAPACITY 2000u
#define SENTRY_MESSAGE UINT32_C(0x45584d43)
#define FRV_HORIZONTAL UINT32_C(0xdb709364)
#define FRV_VERTICAL UINT32_C(0x9c77e648)
#define FRV_MUZZLE UINT32_C(0x57520abf)
#define FRV_YAW_PARENT UINT32_C(0x9b115563)
#define PEERS 4u
#define HELLDIVER_AVATAR UINT64_C(0x4d1c334d294dfa97)

static const HfSet changes[]={
 {HF_FIELD(WeaponMagazine,capacity),HF_U32(SENTRY_CAPACITY)},
 {HF_FIELD(ProjectileWeapon,fire_node),HF_U32(FRV_MUZZLE)},
 {0}
};
static const HfEntityDef definition={
 .size=sizeof definition,.name="somethinglurks/exolab/assault/frv_chin_m206",
 .base=FRV_HMG,.set=changes
};

typedef struct LiveEntity {
 uint64_t resource;
 uint32_t entity,unit,network,authority;
} LiveEntity;

typedef struct SentryFire {
 MlSupportMount mount;
 uint32_t avatar;
 int assigned,held,aimed;
 int32_t rounds;
 float shot_wait;
} SentryFire;

typedef struct SentryCommand {
 uint32_t kind, network, held, active, aimed;
 FrvAim aim;
} SentryCommand;

typedef struct SentryPeer {
 uint64_t peer;
 uint32_t avatar;
 float ttl;
 SentryCommand command;
 SentryFire fire;
} SentryPeer;

static HfMod *mod;
static HfRef entity,unit_model;
static HfFn_EntityDescriptor lookup;
static HfFn_ProjectileFire original_fire;
static int records_valid,assets_ready;
static uint64_t requested_package;
static uint32_t local_avatar,local_chassis,previous_state;
static float poll_wait,send_wait;
static SentryFire local;
static SentryPeer peers[PEERS];
static unsigned trigger_reports,wielder_reports,packet_reports;
static uint32_t reported_local_avatar;
static uint32_t sent_network=UINT32_MAX;
static int sent_held,sent_aimed;
static FrvAim local_aim;

typedef struct FrvRig {
 uint32_t unit,muzzle,yaw,pitch,yaw_parent;
 unsigned visual_state;
} FrvRig;
static FrvRig rigs[16];
static unsigned rig_reports,rig_failures,aim_failures,anchor_failures,sample_failures;
static HfFn_UnitAlive aim_alive;
static HfFn_UnitHasNode aim_has;
static HfFn_UnitNode aim_node;
static HfFn_UnitNumSceneGraphItems aim_count;
static HfFn_UnitWorldPose aim_pose;
static HfFn_UnitResourceName aim_resource;
static HfFn_UnitSetLocalRotation aim_rotate;
static HfFn_UnitSetUnitVisibility aim_show;
static HfFn_UnitFromHandle aim_object;
static HfFn_MainWorld aim_world;
static HfFn_UpdateUnit aim_update;
static int aim_ready;
static int visual_api_reported=-1;
static unsigned socket_reports;
static unsigned mount_pose_reports,blocked_reports,guard_reports;
static int fire_guard_ready;
int exolab_rig_socket_pose(HfMod *,uint32_t,uint32_t,float[16]);

HfRef exolab_frv_chin_resource(void){return entity;}
HfRef exolab_frv_chin_available(void){return records_valid && assets_ready?entity:0;}

static int live_entity(uint32_t id,LiveEntity *out){
 const void *row=lookup && id && id!=UINT32_MAX?lookup(id):NULL;
 return row && !HF_API(mod)->read((uintptr_t)row,out,sizeof *out) && out->entity==id && out->resource;
}
static int is_helldiver(uint32_t id){
 LiveEntity avatar;
 return live_entity(id,&avatar) && avatar.resource==HELLDIVER_AVATAR && avatar.unit;
}

/* Spawn events can identify a lobby player entity. Wieldable uses the
   mission Helldiver, which the player manager names by network id. */
uint32_t exolab_helldiver_avatar_for_peer(uint64_t peer){
 const HfApi *a=HF_API(mod);
 const HfPlayerManager *players=hf_global_PlayerManager(mod);
 uint32_t count;
 if(!peer || !players || !a->entity_of_network ||
    a->read((uintptr_t)&players->count,&count,sizeof count) || count>PEERS)return 0;
 for(unsigned i=0;i<count;i++){
  uint64_t candidate;
  uint32_t network;
  if(a->read((uintptr_t)players+0x2c8u+0x38u*i,&candidate,sizeof candidate) ||
     candidate!=peer || a->read((uintptr_t)players+0x3a8u+0x20u*i,&network,sizeof network) ||
     network>=0x7fffu)continue;
  const uint32_t id=a->entity_of_network(mod,network);
  LiveEntity avatar;
  if(live_entity(id,&avatar) && avatar.network==network && avatar.resource==HELLDIVER_AVATAR && avatar.unit)
   return id;
 }
 return 0;
}

uint32_t exolab_local_helldiver_avatar(void){
 const HfLocalUser *user=hf_global_LocalUser(mod);
 uint64_t peer=0;
 if(user && !HF_API(mod)->read((uintptr_t)&user->peer,&peer,sizeof peer)){
  const uint32_t avatar=exolab_helldiver_avatar_for_peer(peer);
  if(avatar)return avatar;
 }
 return is_helldiver(local_avatar)?local_avatar:0;
}

static int live_mount(const MlSupportMount *mount){
 LiveEntity live;
 return mount->weapon_unit && live_entity(mount->weapon,&live) &&
        live.resource==entity && live.unit==mount->weapon_unit;
}

static uintptr_t unit_entry(const HfApi *a,uintptr_t exe,unsigned slot,unsigned rva){
 uintptr_t entry=0;
 if(a->read(exe+0x27c8f10u+slot,&entry,sizeof entry) || entry!=exe+rva)return 0;
 return entry;
}

static void resolve_unit_table(HfMod *m){
 if(aim_ready && aim_show)return;
 const HfApi *a=HF_API(m);
 size_t size=0;
 const uintptr_t exe=a->module_base("helldivers2.exe",&size);
 if(!exe || size!=60719104u)return;
 const int was_ready=aim_ready;
 if(!aim_alive)aim_alive=(HfFn_UnitAlive)unit_entry(a,exe,0x720,0x1feeb0);
 if(!aim_has)aim_has=(HfFn_UnitHasNode)unit_entry(a,exe,0x6d0,0x1fe590);
 if(!aim_node)aim_node=(HfFn_UnitNode)unit_entry(a,exe,0x6d8,0x1fe5e0);
 if(!aim_count)aim_count=(HfFn_UnitNumSceneGraphItems)unit_entry(a,exe,0x4f8,0x2047b0);
 if(!aim_pose)aim_pose=(HfFn_UnitWorldPose)unit_entry(a,exe,0x90,0x1fd220);
 if(!aim_resource)aim_resource=(HfFn_UnitResourceName)unit_entry(a,exe,0x750,0x1fc120);
 aim_ready=aim_alive && aim_has && aim_node && aim_count && aim_pose && aim_resource &&
           aim_rotate && aim_object && aim_world && aim_update;
 if(aim_ready && !was_ready)a->log(m,"EXOLAB FRV AIM scene graph ready");
 if(aim_ready && !aim_show){
  uintptr_t entries[256];
  if(!a->read(exe+0x27c8f10u,entries,sizeof entries))
   for(unsigned i=0;i<sizeof entries/sizeof *entries;i++){
    if(!aim_show && entries[i]==exe+0x205680u)aim_show=(HfFn_UnitSetUnitVisibility)entries[i];
   }
 }
 const int visuals=!!aim_show;
 if(aim_ready && visuals!=visual_api_reported){
  visual_api_reported=visuals;
  a->log(m,"EXOLAB FRV CHIN visual API visibility=%d",visuals);
 }
}

static void resolve_aim(HfMod *m){
 aim_alive=hf_fn_UnitAlive(m);
 aim_has=hf_fn_UnitHasNode(m);
 aim_node=hf_fn_UnitNode(m);
 aim_count=hf_fn_UnitNumSceneGraphItems(m);
 aim_pose=hf_fn_UnitWorldPose(m);
 aim_resource=hf_fn_UnitResourceName(m);
 aim_rotate=hf_fn_UnitSetLocalRotation(m);
 aim_show=hf_fn_UnitSetUnitVisibility(m);
 aim_object=hf_fn_UnitFromHandle(m);
 aim_world=hf_fn_MainWorld(m);
 aim_update=hf_fn_UpdateUnit(m);
 resolve_unit_table(m);
}

static FrvRig *mount_rig(const MlSupportMount *mount){
 if(!aim_ready || !live_mount(mount) ||
    !aim_alive(mount->weapon_unit))return NULL;
 const uint32_t unit=mount->weapon_unit;
 FrvRig *rig=&rigs[unit%16u];
 if(rig->unit==unit)return rig;
 const uint64_t resource=aim_resource(unit);
 const uint32_t count=aim_count(unit);
 const uint32_t names[]={FRV_HORIZONTAL,FRV_VERTICAL,FRV_MUZZLE,FRV_YAW_PARENT};
 uint32_t nodes[4]={0},found=0;
 for(unsigned i=0;i<4;i++){
  if(aim_has(unit,names[i]))nodes[i]=aim_node(unit,names[i]);
  if(nodes[i] && nodes[i]<count)found|=1u<<i;
 }
 /* Authored stock hierarchy on the pinned build:
  * boss (14) -> horizontal_axis (15) -> vertical_axis (16) -> gun (17)
  * -> attach_muzzle (21). Some live units omit names from their lookup. */
 if(resource!=unit_model || !frv_bind_nodes(count,found,nodes)){
  if(rig_failures<8u){
   rig_failures++;
   HF_API(mod)->log(mod,"EXOLAB FRV AIM rig rejected unit=%u model=%016llx nodes=%u names=%x ids=%u/%u/%u/%u",
     unit,(unsigned long long)resource,count,found,nodes[0],nodes[1],nodes[2],nodes[3]);
  }
  return NULL;
 }
 *rig=(FrvRig){.unit=unit,.muzzle=nodes[2],.yaw=nodes[0],.pitch=nodes[1],.yaw_parent=nodes[3]};
 if(rig_reports++<12u)HF_API(mod)->log(mod,"EXOLAB FRV AIM rig gun=%u unit=%u traverse=%u elevation=%u muzzle=%u base=%u names=%x",
                                  mount->weapon,unit,rig->yaw,rig->pitch,rig->muzzle,rig->yaw_parent,found);
 return rig;
}

static int read_pose(const FrvRig *rig,uint32_t node,float pose[16]){
 const float *src=aim_pose(rig->unit,(int32_t)node);
 return src && !HF_API(mod)->read((uintptr_t)src,pose,16*sizeof *pose) && frv_pose_basis(pose);
}

static int sample_aim(const MlSupportMount *mount,FrvAim *aim){
 const FrvRig *rig=mount_rig(mount);
 float base[16],muzzle[16],socket[16],origin[3],direction[3];
 if(!rig)return 0;
 const int have_base=read_pose(rig,rig->yaw_parent,base);
 const int have_muzzle=read_pose(rig,rig->muzzle,muzzle);
 const int have_socket=exolab_rig_socket_pose(mod,mount->chassis_unit,ML_FRV_CHIN_SOCKET,socket) &&
                       frv_pose_basis(socket);
 float distance2=0.f;
 if(have_socket && have_muzzle)
  for(unsigned i=0;i<3;i++){
   const float delta=muzzle[12+i]-socket[12+i];
   distance2+=delta*delta;
  }
 const int muzzle_near=have_muzzle && (!have_socket || distance2<36.f);
 if(muzzle_near)memcpy(origin,muzzle+12,sizeof origin);
 else if(have_socket)
  for(unsigned i=0;i<3;i++)origin[i]=socket[12+i]+1.60f*socket[4+i]+.54f*socket[8+i];
 const int sampled=(muzzle_near || have_socket) && (have_base || have_socket) &&
                   exolab_chin_converge(mod,mount,origin,direction);
 float *basis=have_base && muzzle_near?base:socket;
 /* The chin socket is rolled around forward. Solve the pilot angles upright. */
 if(sampled)for(unsigned k=0;k<3;k++){basis[k]=-basis[k];basis[8+k]=-basis[8+k];}
 const int solved=sampled && frv_angles(basis,direction,aim);
 if(solved && (!have_base || !muzzle_near) && socket_reports<6u){
  socket_reports++;
  HF_API(mod)->log(mod,"EXOLAB FRV AIM using chin socket gun=%u basis=%d muzzle=%d distance2=%.3f",
                  mount->weapon,have_base,have_muzzle,(double)distance2);
 }
 if(!solved && sample_failures<6u){
  sample_failures++;
  HF_API(mod)->log(mod,"EXOLAB FRV AIM sample unavailable gun=%u basis=%d muzzle=%d socket=%d camera=%d",
                  mount->weapon,have_base,have_muzzle,have_socket,sampled);
 }
 return solved;
}

static int apply_aim(const MlSupportMount *mount,FrvAim aim){
 if(!aim_ready || !live_mount(mount) || !frv_aim_valid(aim) || !aim_alive(mount->weapon_unit))return 0;
 const uint32_t unit=mount->weapon_unit;
 if(aim_resource(unit)!=unit_model)return 0;
 void *object=aim_object(unit),*world=aim_world(),*unit_world=NULL,*parent=NULL;
 void *hull=aim_object(mount->chassis_unit);
 if(!object || !world || HF_API(mod)->read((uintptr_t)object+0x18u,&unit_world,sizeof unit_world) ||
    world!=unit_world || !hull ||
    HF_API(mod)->read((uintptr_t)object+0x1d0u,&parent,sizeof parent) || parent!=hull){
  if(anchor_failures<6u){
   anchor_failures++;
   HF_API(mod)->log(mod,"EXOLAB FRV AIM anchor unavailable gun=%u main_world=%d parent_matches=%d linked=%d",
                   mount->weapon,world && world==unit_world,hull && parent==hull,parent!=NULL);
  }
  return 0;
 }
 const FrvRig *rig=mount_rig(mount);
 if(rig){
  _Alignas(16) float yaw[4],pitch[4];
  frv_pivot_rotations((FrvAim){-aim.yaw,-aim.pitch},yaw,pitch);
  aim_rotate(unit,(int32_t)rig->yaw,yaw);
  aim_rotate(unit,(int32_t)rig->pitch,pitch);
 }
 aim_update(world,object);
 return rig!=NULL;
}

static void validate(HfMod *m,HfEvent event,void *user){
 (void)event;(void)user;
 resolve_unit_table(m);
 const HfUnit *unit=hf_record(m,FRV_HMG,HfUnit);
 const HfProjectileWeapon *gun=hf_record(m,FRV_HMG,HfProjectileWeapon);
 const HfProjectileWeapon *own=hf_record(m,entity,HfProjectileWeapon);
 const HfWeaponMagazine *ammo=hf_record(m,entity,HfWeaponMagazine);
 const HfWeaponMagazine *stock_ammo=hf_record(m,FRV_HMG,HfWeaponMagazine);
 records_valid=entity && unit && unit->unit && gun && !gun->projectile_entity &&
    gun->projectile==HF_PROJECTILE_MG206_HEAVY_MACHINE_GUN && !gun->rpc_synced_fire_events &&
    own && own!=gun && own->fire_node==FRV_MUZZLE && own->projectile==gun->projectile &&
    !own->projectile_entity && !own->rpc_synced_fire_events &&
    ammo && ammo!=stock_ammo && ammo->capacity==SENTRY_CAPACITY;
 unit_model=unit?unit->unit:0;
 assets_ready=0;requested_package=0;
 HF_API(m)->log(m,"EXOLAB FRV CHIN validation=%s unit=%016llx round=%u synced_fire=%u muzzle=%08x magazine=%u",
  records_valid?"passed":"failed",(unsigned long long)unit_model,gun?gun->projectile:0,
  own?(unsigned)own->rpc_synced_fire_events:0,own?own->fire_node:0,ammo?ammo->capacity:0);
}

static void check_assets(void){
 if(!records_valid || assets_ready)return;
 const HfApi *a=HF_API(mod);
 HfFn_CanGetResource can_get=hf_fn_CanGetResource(mod);
 HfFn_PackageHasLoaded loaded=hf_fn_PackageHasLoaded(mod);
 const HfLoadoutPackage *donor=hf_record(mod,FRV_HMG,HfLoadoutPackage);
 HfStratagemSettings row;
 const uintptr_t address=a->stratagem_row(HF_STRATAGEM_M102_GUNNER_FRV);
 uint64_t package=0;
 if(address && !a->read(address,&row,sizeof row) &&
    row.type==HF_STRATAGEM_M102_GUNNER_FRV && row.stable_id==UINT32_C(0xea902c4b) &&
    row.package!=UINT64_MAX)package=row.package;
 if((can_get && can_get(a->resource_hash("unit"),unit_model)) ||
    (loaded && ((donor && donor->package && loaded(donor->package)) ||
                (package && loaded(package))))){
  assets_ready=1;
  a->log(mod,"EXOLAB FRV CHIN stock assets resident");
 }else if(package && package!=requested_package){
  requested_package=package;
  const int status=a->load_package(mod,package);
  assets_ready=status==HF_PACKAGE_RESIDENT;
  a->log(mod,"EXOLAB FRV CHIN catalogue package=%016llx status=%d",(unsigned long long)package,status);
 }
}

/* Same Wieldable manager layout used by the Assault chin gun in EXOLab .108. */
static int read_wielder(uint32_t weapon,uint32_t *avatar){
 const HfApi *a=HF_API(mod);
 const HfWieldableManager *manager=hf_global_WieldableManager(mod);
 uintptr_t wielders=0;
 struct {uintptr_t entries; uint32_t capacity,empty,multiplier;} map;
 if(!manager || a->read((uintptr_t)manager+0x18,&map,20) || !map.entries ||
    !map.capacity || map.capacity>1048576u || weapon==map.empty ||
    a->read((uintptr_t)&manager->wielders,&wielders,sizeof wielders) || !wielders)return 0;
 uint32_t slot=(weapon*map.multiplier)%map.capacity;
 for(uint32_t i=0;i<map.capacity && i<4096u;i++){
  uint32_t row[2];
  if(a->read(map.entries+8ull*slot,row,sizeof row) || row[0]==map.empty)return 0;
  if(row[0]==weapon)return row[1]<map.capacity &&
    !a->read(wielders+4ull*row[1],avatar,sizeof *avatar);
  if(++slot==map.capacity)slot=0;
 }
 return 0;
}

static int trigger_level(uint32_t weapon,int held){
 HfFn_WeaponApplyReplicatedTrigger trigger=hf_fn_WeaponApplyReplicatedTrigger(mod);
 HfWeaponManager *manager=hf_global_WeaponManager(mod);
 if(!trigger || !manager)return 0;
 const uint32_t state=held!=0;
 uint32_t cursor=0;
 trigger(manager,weapon,(const uint8_t*)&state,&cursor);
 return cursor==4u;
}

static void release(SentryFire *fire){
 if(fire->avatar && live_mount(&fire->mount)){
  uint32_t avatar;
  if(read_wielder(fire->mount.weapon,&avatar) && avatar==fire->avatar){
   if(fire->held)trigger_level(fire->mount.weapon,0);
   HfFn_SetWielder set=hf_fn_SetWielder(mod);
   if(set && fire->assigned)set(0,fire->mount.weapon,0);
  }
 }
 *fire=(SentryFire){0};
}

static int check_mount(const MlSupportMount *mount){
 /* The native mount owns the FRV root throughout delivery and play. */
 if(mount->network>=0x7fffu)return 0;
 FrvRig *rig=mount_rig(mount);
 if(!rig)return 0;
 float root[16],muzzle[16];
 const int root_valid=read_pose(rig,0,root);
 const int muzzle_valid=exolab_frv_chin_muzzle(mount,muzzle);
 const int valid=root_valid && muzzle_valid;
 const unsigned state=valid?1u:2u;
 if(rig->visual_state!=state){
  if(aim_show){
   aim_show(rig->unit,(uint8_t)valid,1);
   rig->visual_state=state;
  }
  if(mount_pose_reports<12u){
   mount_pose_reports++;
   HF_API(mod)->log(mod,"EXOLAB FRV CHIN native mount hull=%u gun=%u root=%d muzzle=%d",
                   mount->chassis,mount->weapon,root_valid,muzzle_valid);
  }
 }
 return valid;
}

static unsigned fire_weapon(SentryFire *fire,const MlSupportMount *mount,uint32_t avatar,
                            const FrvAim *aim,int held,float dt){
 const HfApi *a=HF_API(mod);
 if(fire->mount.weapon!=mount->weapon || fire->mount.weapon_unit!=mount->weapon_unit ||
    fire->avatar!=avatar)release(fire);
 if(!is_helldiver(avatar)){
  release(fire);
  return ML_SUPPORT_AUTHORITY_PENDING;
 }
 const int authority=a->is_authority(mod,mount->weapon);
 if(authority<0 || !live_mount(mount))return ML_SUPPORT_MOUNT_MISSING;
 if(!fire->avatar){
  uint32_t current;
  HfFn_SetWielder set=hf_fn_SetWielder(mod);
  if(!set || !read_wielder(mount->weapon,&current)){
   if(wielder_reports++<12u)a->log(mod,"EXOLAB FRV CHIN missing live wieldable gun=%u authority=%d",mount->weapon,authority);
   return ML_SUPPORT_TRIGGER_UNAVAILABLE;
  }
  if(current!=avatar && current && current!=UINT32_MAX)return ML_SUPPORT_AUTHORITY_PENDING;
  const int assign=current!=avatar;
  if(assign)set(0,mount->weapon,avatar);
  if(!read_wielder(mount->weapon,&current) || current!=avatar){
   if(wielder_reports++<12u)a->log(mod,"EXOLAB FRV CHIN wielder claim refused gun=%u avatar=%u current=%u authority=%d",
                      mount->weapon,avatar,current,authority);
   return ML_SUPPORT_TRIGGER_UNAVAILABLE;
  }
  *fire=(SentryFire){.mount=*mount,.avatar=avatar,.assigned=assign,.rounds=-1};
  if(wielder_reports++<12u)a->log(mod,"EXOLAB FRV CHIN wielder claimed gun=%u pilot=%u authority=%d assigned=%d",
                   mount->weapon,avatar,authority,assign);
 }else{
  uint32_t current;
  if(!read_wielder(mount->weapon,&current) || current!=avatar){release(fire);return ML_SUPPORT_AUTHORITY_PENDING;}
 }
 fire->aimed=aim!=NULL;
 HfFn_MagazineRounds rounds=hf_fn_MagazineRounds(mod);
 HfWeaponManager *manager=hf_global_WeaponManager(mod);
 const int32_t count=rounds && manager?rounds(manager,mount->weapon):-1;
 if(count<0 || count>(int32_t)SENTRY_CAPACITY+1){
  release(fire);
  return ML_SUPPORT_TRIGGER_UNAVAILABLE;
 }
 float muzzle[16];
 const int down=held && count>0 && fire_guard_ready && exolab_frv_chin_muzzle(mount,muzzle);
 if(held && count>0 && !down && blocked_reports<8u){
  blocked_reports++;
  a->log(mod,"EXOLAB FRV CHIN trigger blocked gun=%u authority=%d guard=%d muzzle unavailable",
         mount->weapon,authority,fire_guard_ready);
 }
 if(fire->held!=down){
  int accepted=trigger_level(mount->weapon,down);
  if(trigger_reports++<24u)a->log(mod,"EXOLAB FRV CHIN native trigger gun=%u held=%d accepted=%d authority=%d rounds=%d",
                     mount->weapon,down,accepted,authority,count);
  if(!accepted){release(fire);return ML_SUPPORT_TRIGGER_UNAVAILABLE;}
  fire->held=down;
  fire->shot_wait=0.f;
 }else if(down){
  if(count<fire->rounds)fire->shot_wait=0.f;
  else fire->shot_wait+=dt;
 }
 fire->rounds=count;
 if(!count)return ML_SUPPORT_EMPTY;
 if(!down)return ML_SUPPORT_READY;
 return authority==1 && fire->shot_wait>.7f?ML_SUPPORT_TRIGGER_UNAVAILABLE:ML_SUPPORT_FIRING;
}

static void send_level(uint32_t network,const FrvAim *aim,int held,float dt){
 const HfApi *a=HF_API(mod);
 HfSession session={0};
 a->session(mod,&session);
 if(session.role==HF_SESSION_SOLO || !a->send)return;
 send_wait-=dt;
 /* Replicate angles relative to the chin so the mount moves with its hull. */
 if(sent_network<0x7fffu && sent_network!=network){
  const SentryCommand off={.kind=SENTRY_MESSAGE,.network=sent_network};
  a->send(mod,HF_TO_ALL,&off,sizeof off);
  sent_network=UINT32_MAX;sent_held=sent_aimed=0;
 }
 const int aimed=aim!=NULL;
 if(network>=0x7fffu ||
    (send_wait>0.f && sent_network==network && sent_held==held && sent_aimed==aimed))return;
 const SentryCommand command={.kind=SENTRY_MESSAGE,.network=network,.held=(uint32_t)held,
                              .active=1,.aimed=(uint32_t)aimed,.aim=aim?*aim:(FrvAim){0}};
 if(!a->send(mod,HF_TO_ALL,&command,sizeof command)){
  sent_network=network;sent_held=held;sent_aimed=aimed;send_wait=.05f;
 }
}

static unsigned local_tick(const MlSupportMount *mount,int held,float dt){
 if(!mount || local_chassis!=mount->chassis)local_aim=(FrvAim){0};
 local_chassis=mount?mount->chassis:0;
 if(!mount || !mount->weapon || !mount->weapon_unit || !check_mount(mount)){
  release(&local);
  send_level(UINT32_MAX,NULL,0,dt);
  if(!mount)return 0;
  if(!records_valid)return ML_SUPPORT_VALIDATION_FAILED;
  return assets_ready?ML_SUPPORT_MOUNT_MISSING:ML_SUPPORT_WAITING;
 }
 const uint32_t avatar=exolab_local_helldiver_avatar();
 if(!avatar){
  release(&local);
  send_level(UINT32_MAX,NULL,0,dt);
  return ML_SUPPORT_AUTHORITY_PENDING;
 }
 if(reported_local_avatar!=avatar){
  reported_local_avatar=avatar;
  HF_API(mod)->log(mod,"EXOLAB FRV CHIN resolved local Helldiver avatar=%u",avatar);
 }
 const int sampled=sample_aim(mount,&local_aim);
 const int applied=apply_aim(mount,sampled?local_aim:(FrvAim){0});
 const FrvAim *aim=sampled && applied?&local_aim:NULL;
 if(!aim && held && aim_failures<8u){
  aim_failures++;
  HF_API(mod)->log(mod,"EXOLAB FRV AIM fixed-forward fallback hull=%u gun=%u api=%d sampled=%d pose=%d",
                  mount->chassis,mount->weapon,aim_ready,sampled,applied);
 }
 const unsigned state=fire_weapon(&local,mount,avatar,aim,held,dt);
 send_level(mount->network,aim,local.held,dt);
 if(held && state==ML_SUPPORT_READY && HF_API(mod)->is_authority(mod,mount->weapon)==0)
  return ML_SUPPORT_AUTHORITY_PENDING;
 if(!aim && state==ML_SUPPORT_READY)return ML_SUPPORT_AIM_UNAVAILABLE;
 return state;
}
void exolab_frv_chin_pilot(uint32_t chassis,int held,float dt){
 MlSupportMount mount;
 local_tick(chassis && exolab_frv_chin_mount(chassis,&mount)?&mount:NULL,held,dt);
}

void exolab_frv_chin_observe(uint32_t chassis){
 if(chassis==local_chassis)return;
 MlSupportMount mount;
 if(exolab_frv_chin_mount(chassis,&mount) && mount.weapon_unit)check_mount(&mount);
}

int exolab_frv_chin_muzzle(const MlSupportMount *mount,float pose[16]){
 const FrvRig *rig=mount_rig(mount);
 float socket[16];
 return rig && read_pose(rig,rig->muzzle,pose) &&
        exolab_rig_socket_pose(mod,mount->chassis_unit,ML_FRV_CHIN_SOCKET,socket) &&
        frv_pose_basis(socket) && frv_socket_near(pose,socket);
}

int32_t exolab_frv_chin_ammo(uint32_t chassis,uint32_t chassis_unit){
 MlSupportMount mount;
 if(!exolab_frv_chin_mount(chassis,&mount) || mount.chassis_unit!=chassis_unit)return 0;
 HfFn_MagazineRounds rounds=hf_fn_MagazineRounds(mod);
 HfWeaponManager *manager=hf_global_WeaponManager(mod);
 if(!rounds || !manager || !live_mount(&mount))return -1;
 const int32_t count=rounds(manager,mount.weapon);
 return count>=0 && count<=(int32_t)SENTRY_CAPACITY?count+1:-1;
}

static SentryPeer *find_peer(uint64_t peer,int allocate){
 SentryPeer *free_slot=NULL;
 for(unsigned i=0;i<PEERS;i++){
  if(peers[i].peer==peer)return &peers[i];
  if(!free_slot && !peers[i].avatar)free_slot=&peers[i];
 }
 if(!allocate || !free_slot)return NULL;
 *free_slot=(SentryPeer){.peer=peer};
 return free_slot;
}

static void local_weapon(HfMod *m,const HfWeaponEvent *event,void *user){
 (void)m;(void)user;
 if(is_helldiver(event->avatar))local_avatar=event->avatar;
}

static void player_down(HfMod *m,const HfPlayerEvent *event,void *user){
 (void)m;(void)user;
 if(event->local){release(&local);local_avatar=0;return;}
 if(!event->peer)return;
 SentryPeer *entry=find_peer(event->peer,0);
 if(entry){release(&entry->fire);*entry=(SentryPeer){0};}
}

static void receive(HfMod *m,const HfEventInfo *event,void *user){
 (void)user;
 const HfApi *a=HF_API(m);
 if(!records_valid || event->size<sizeof(HfMessageEvent) || a->game_state(m)!=HF_STATE_MISSION)return;
 const HfMessageEvent *message=(const HfMessageEvent*)event;
 if(!message->from || message->bytes!=sizeof(SentryCommand))return;
 SentryCommand command;
 memcpy(&command,message->data,sizeof command);
 if(command.kind!=SENTRY_MESSAGE || command.network>=0x7fffu ||
    !frv_input_valid(command.active,command.held,command.aimed,command.aim))return;
 SentryPeer *entry=find_peer(message->from,0);
 if(!command.active){
  if(entry && entry->command.network==command.network){
   release(&entry->fire);
   *entry=(SentryPeer){0};
  }
  return;
 }
 const uint32_t chassis=a->entity_of_network(m,command.network);
 if(!chassis || chassis==local_chassis || !exolab_frv_chin_peer(message->from,chassis)){
  if(entry && !command.held && entry->command.network==command.network){
   release(&entry->fire);*entry=(SentryPeer){0};
  }
  return;
 }
 const uint32_t avatar=exolab_helldiver_avatar_for_peer(message->from);
 if(!avatar)return;
 if(!entry)entry=find_peer(message->from,1);
 if(!entry)return;
 if(entry->avatar!=avatar)release(&entry->fire);
 entry->avatar=avatar;
 if(packet_reports++<12u)a->log(m,"EXOLAB FRV AIM remote input chassis=%u avatar=%u held=%u aimed=%u yaw=%.3f pitch=%.3f",
                                chassis,avatar,command.held,command.aimed,
                                (double)command.aim.yaw,(double)command.aim.pitch);
 entry->ttl=.35f;
 entry->command=command;
}

static void tick(HfMod *m,float dt,void *user){
 (void)user;
 const HfApi *a=HF_API(m);
 if(!(dt>0.f && dt<=.5f))return;
 const uint32_t state=a->game_state(m);
 if(previous_state==HF_STATE_MISSION && state!=HF_STATE_MISSION){
  release(&local);
  for(unsigned i=0;i<PEERS;i++)release(&peers[i].fire);
  memset(peers,0,sizeof peers);
  memset(rigs,0,sizeof rigs);
  local_avatar=0;local_chassis=0;sent_network=UINT32_MAX;
  assets_ready=0;poll_wait=0.f;
 }
 previous_state=state;
 poll_wait-=dt;
 if(poll_wait<=0.f){
  poll_wait=.75f;
  resolve_unit_table(m);
  check_assets();
 }
 if(!records_valid || state!=HF_STATE_MISSION)return;
 for(unsigned i=0;i<PEERS;i++){
  SentryPeer *entry=&peers[i];
  if(entry->ttl<=0.f)continue;
  entry->ttl-=dt;
  if(entry->ttl<=0.f){
   release(&entry->fire);
   *entry=(SentryPeer){0};
   continue;
  }
  const uint32_t chassis=a->entity_of_network(m,entry->command.network);
  MlSupportMount mount;
  if(!chassis || chassis==local_chassis || !exolab_frv_chin_mount(chassis,&mount) ||
     mount.network!=entry->command.network || !mount.weapon || !check_mount(&mount)){
   release(&entry->fire);
   continue;
  }
  const FrvAim *aim=entry->command.aimed?&entry->command.aim:NULL;
  apply_aim(&mount,aim?*aim:(FrvAim){0});
  fire_weapon(&entry->fire,&mount,entry->avatar,aim,entry->command.held,dt);
 }
}

static void trace_fire(void *manager,uint32_t weapon,uint8_t r8,uint64_t r9,uint32_t s5,uint32_t type,
                       uint64_t s7,uint32_t s8,float s9,float s10,float s11){
 LiveEntity live;
 extern int exolab_mgl_validate_shot(HfMod*,uint64_t,uint32_t);
 const int valid=live_entity(weapon,&live);
 if(valid && !exolab_mgl_validate_shot(mod,live.resource,live.unit))return;
 if(valid && live.resource==entity){
  const SentryFire *fire=local.mount.weapon==weapon?&local:NULL;
  for(unsigned i=0;!fire && i<PEERS;i++)
   if(peers[i].fire.mount.weapon==weapon)fire=&peers[i].fire;
  const unsigned owned=live.authority&1u;
  float muzzle[16]={0};
  const int have_muzzle=fire && fire->mount.weapon_unit==live.unit &&
                        exolab_frv_chin_muzzle(&fire->mount,muzzle);
  if(!have_muzzle){
   if(guard_reports<8u){
    guard_reports++;
    HF_API(mod)->log(mod,"EXOLAB FRV CHIN native shot blocked invalid muzzle gun=%u authority=%u",weapon,owned);
   }
   return;
  }
 }
 extern void exolab_amc_dispatch(HfFn_ProjectileFire,uint64_t,uint32_t,void*,uint32_t,uint8_t,uint64_t,uint32_t,uint32_t,uint64_t,uint32_t,float,float,float);
 exolab_amc_dispatch(original_fire,valid?live.resource:0,valid?live.unit:0,manager,weapon,r8,r9,s5,type,s7,s8,s9,s10,s11);
}

static void game_loaded(HfMod *m,HfEvent event,void *user){
 (void)event;(void)user;
 lookup=hf_fn_EntityDescriptor(m);
 resolve_aim(m);
 const int trace=hf_hook_ProjectileFire(m,trace_fire,&original_fire,0);
 fire_guard_ready=!trace && original_fire!=NULL;
 HF_API(m)->log(m,"EXOLAB FRV AIM descriptor=%d fire trace=%d pose=%d hierarchy=%d rotate=%d refresh=%d",
                !!lookup,!trace,!!aim_pose,!!(aim_has && aim_node && aim_count && aim_resource),
                !!aim_rotate,!!(aim_world && aim_object && aim_update));
}

int exolab_frv_chin_init(const HfApi *a,HfMod *m){
 if(!a || !m || a->version<18)return 1;
 mod=m;
 entity=a->register_entity(m,&definition);
 if(entity==FRV_HMG)entity=0;
 if(!entity){a->log(m,"EXOLAB FRV CHIN private entity registration failed");return 0;}
 if(hf_on_entities_ready(m,validate,NULL) || hf_on_game_thread(m,tick,NULL) ||
    hf_on_game_loaded(m,game_loaded,NULL) || hf_on_weapon(m,local_weapon,NULL,0) ||
    hf_on_player_down(m,player_down,NULL,0))return 1;
 return hf_subscribe_(m,HF_ON_MESSAGE,HF_LISTENER_(receive),NULL,0);
}
