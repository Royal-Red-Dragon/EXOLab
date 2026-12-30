#ifndef EXOLAB_ML_STRATAGEM_LAUNCHER_H
#define EXOLAB_ML_STRATAGEM_LAUNCHER_H

/* Build 25480438 vehicle permission and beacon controller layouts.
 * EXO Beacon Launcher's native source was used to check field meanings. */
#define ML_LAUNCHER_BEACON UINT64_C(0x16f397ca5f51f271)
#define ML_LAUNCHER_AVATAR UINT64_C(0x4d1c334d294dfa97)
#define ML_LAUNCHER_PERMISSION 5u

static uintptr_t ml_launcher_beacon_global;
static uintptr_t ml_launcher_permission;
static uint64_t ml_launcher_resource;
static uint32_t ml_launcher_avatar, ml_launcher_mount, ml_launcher_selection[3];
static uint64_t ml_launcher_peer;
static uintptr_t ml_launcher_context;
static uint32_t ml_launcher_last_beacon;
static float ml_launcher_throw_wait;
static HfMod *ml_launcher_mod;
typedef uintptr_t (*MlLauncherThrow)(void *context,uint32_t entity,uint32_t action);
static MlLauncherThrow ml_launcher_original_throw;
static uintptr_t ml_launcher_throw(void *context,uint32_t entity,uint32_t action);

static int ml_launcher_read(const HfApi *api,uintptr_t p,void *out,size_t size){
 return p>=65536 && p<(UINT64_C(1)<<47)-size && api->read(p,out,size)==0;
}
static uintptr_t ml_launcher_pointer(const HfApi *api,uintptr_t at){
 uintptr_t p=0;
 if(!ml_launcher_read(api,at,&p,sizeof p) || p<65536 || p>=(UINT64_C(1)<<47))return 0;
 return p;
}
static int ml_launcher_index(const HfApi *api,uintptr_t address,uint32_t key,uint32_t *index){
 struct {uintptr_t rows;uint32_t capacity,empty,multiplier;} map={0};
 if(!ml_launcher_read(api,address,&map,20) || !map.capacity || map.capacity>65536 ||
    (map.capacity&(map.capacity-1)) || key==map.empty || !map.rows)return 0;
 uint32_t slot=key*map.multiplier;
 for(uint32_t n=0;n<map.capacity && n<128;n++,slot++){
  uint32_t row[2];
  if(!ml_launcher_read(api,map.rows+8u*(slot&(map.capacity-1)),row,sizeof row) ||
     row[0]==map.empty)return 0;
  if(row[0]==key && row[1]<262144){*index=row[1];return 1;}
 }
 return 0;
}
static int ml_launcher_same_words(const uint32_t *left,const uint32_t *right,unsigned count){
 for(unsigned i=0;i<count;i++)if(left[i]!=right[i])return 0;
 return 1;
}
static void ml_launcher_init(HfMod *mod){
 const HfApi *api=HF_API(mod);
 size_t size=0;
 uintptr_t base=api->module_base("game.dll",&size);
 const uintptr_t offset=0x6a357e;
 uint8_t op[26];
 int32_t displacement;
 /* A RIP-relative load followed by the beacon map-capacity access. */
 if(!api->write_u32_if || !base || size<=offset+sizeof op ||
    !ml_equal(api->build_id(),"25480438") ||
    !ml_launcher_read(api,base+offset,op,sizeof op) ||
    op[0]!=0x48 || op[1]!=0x8b || op[2]!=0x3d ||
    op[7]!=0x45 || op[8]!=0x33 || op[9]!=0xff ||
    op[21]!=0x44 || op[22]!=0x8b || op[23]!=0x57 || op[24]!=0x38){
  api->log(mod,"EXOLAB LAUNCHER: build or beacon controller layout unavailable");
  return;
 }
 __builtin_memcpy(&displacement,op+3,sizeof displacement);
 intptr_t location=(intptr_t)offset+7+displacement;
 if(location<0 || (size_t)location>size-sizeof(uintptr_t))return;
 /* The mounted input call passes the avatar's context, entity and action
  * hash. Require its expected direct call and the callee's prologue. */
 const uintptr_t input=0xa7df87u, target=0xa90ae0u;
 uint8_t call[5];
 int32_t relative;
 if(size<=target+64 || !api->code_matches || !api->hook_ex ||
    !api->code_matches(base+input+36,"48 8B 4C 24 58 41 B8 4D 0F D0 B5 41 8B 57 0C 48 81 C1 D0 08 00 00 E8") ||
    !ml_launcher_read(api,base+input+58,call,sizeof call) || call[0]!=0xe8 ||
    !api->code_matches(base+target,"4C 8B DC 55 53 56 41 55 49 8D AB D8 F5 FF FF 48 81 EC 08 0B 00 00")){
  api->log(mod,"EXOLAB LAUNCHER: throw handler layout unavailable; permission left disabled");
  return;
 }
 __builtin_memcpy(&relative,call+1,4);
 if((intptr_t)(input+63)+relative!=(intptr_t)target)return;
 ml_launcher_mod=mod;
 if(api->hook_ex(mod,base+target,(void*)ml_launcher_throw,(void**)&ml_launcher_original_throw,0)){
  api->log(mod,"EXOLAB LAUNCHER: throw handler hook unavailable; permission left disabled");
  return;
 }
 ml_launcher_beacon_global=base+(uintptr_t)location;
 api->log(mod,"EXOLAB LAUNCHER: beacon controller and one-shot throw handler recognized");
}
static uintptr_t ml_launcher_private_vehicle(HfMod *mod,uint64_t resource){
 const HfApi *api=HF_API(mod);
 uint32_t stride=0;
 uintptr_t row=api->component_record("VehicleComponentData",resource,&stride);
 if(row && stride==0xe78u)return row;
 /* The Beta's named profile may omit component 91. Check the component
  * table shape and require the EXOLab resource to own its row exclusively. */
 uintptr_t entity_manager=(uintptr_t)hf_global_EntityManager(mod);
 uintptr_t table=entity_manager?ml_launcher_pointer(api,entity_manager+0xf12750):0;
 uint32_t header[8];
 struct {uint64_t resource;uint32_t index,reserved;} records[40];
 if(!table || !ml_launcher_read(api,table-32,header,sizeof header) ||
    header[0]!=91 || header[5]!=0x280+21*0xe78 ||
    !ml_launcher_read(api,table,records,sizeof records))return 0;
 uint32_t index=UINT32_MAX;
 for(unsigned i=0;i<40;i++){
  if(records[i].resource!=resource)continue;
  if(index!=UINT32_MAX || records[i].reserved || records[i].index<21 || records[i].index>=213)return 0;
  index=records[i].index;
 }
 if(index==UINT32_MAX)return 0;
 unsigned owners=0;
 for(unsigned i=0;i<40;i++)if(records[i].resource && records[i].index==index)owners++;
 return owners==1?table+0x280+(uintptr_t)index*0xe78:0;
}
static int ml_launcher_prepare(HfMod *mod,uint64_t resource){
 const HfApi *api=HF_API(mod);
 if(!ml_launcher_beacon_global || !ml_launcher_original_throw)return 0;
 if(ml_launcher_resource && ml_launcher_resource!=resource){
  uintptr_t old=ml_launcher_private_vehicle(mod,ml_launcher_resource);
  if(old && ml_launcher_permission>=old+0xd90 && ml_launcher_permission<old+0xda4 &&
     api->write_u32_if(mod,ml_launcher_permission,ML_LAUNCHER_PERMISSION,0))return 0;
  ml_launcher_permission=0;
  ml_launcher_resource=0;
 }
 if(!resource)return 0;
 uintptr_t row=ml_launcher_private_vehicle(mod,resource);
 uint32_t list[5];
 if(!row || !ml_launcher_read(api,row+0xd90,list,sizeof list))return 0;
 for(unsigned i=0;i<5;i++)if(list[i]==ML_LAUNCHER_PERMISSION)return 1;
 for(unsigned i=0;i<5;i++){
  if(list[i])continue;
  uintptr_t address=row+0xd90+i*4;
  if(api->write_u32_if(mod,address,0,ML_LAUNCHER_PERMISSION))return 0;
  ml_launcher_permission=address;
  ml_launcher_resource=resource;
  api->log(mod,"EXOLAB LAUNCHER: private vehicle permission set resource=%016llx",(unsigned long long)resource);
  return 1;
 }
 return 0;
}
static void ml_launcher_reset(void){
 ml_launcher_avatar=0;
 ml_launcher_peer=0;
 ml_launcher_mount=0;
 ml_launcher_context=0;
 ml_launcher_last_beacon=0;
 ml_launcher_selection[0]=0;
 ml_launcher_throw_wait=0;
}
static void ml_launcher_move_during_menu(HfMod *mod,uintptr_t avatars,uint32_t avatar_index,
                                         uint32_t mount,uintptr_t descriptor){
 const HfApi *api=HF_API(mod);
 if(!api->is_authority || api->is_authority(mod,mount)!=1)return;
 uintptr_t vehicles=(uintptr_t)hf_global_VehicleManager(mod);
 uint32_t index,count,type;
 if(!vehicles || !ml_launcher_index(api,vehicles+0x38,mount,&index) ||
    !ml_launcher_read(api,vehicles+0x24,&count,4) || index>=count)return;
 uintptr_t owners=ml_launcher_pointer(api,vehicles+0x50);
 uintptr_t rows=ml_launcher_pointer(api,vehicles+0x58);
 uintptr_t types=ml_launcher_pointer(api,vehicles+0x60);
 if(!rows || !owners || !types || ml_launcher_pointer(api,owners+8u*index)!=descriptor ||
    !ml_launcher_read(api,types+8u*index+4,&type,4) || type!=2)return;
 float movement[3];
 uint8_t enabled=0;
 uintptr_t row=rows+0x30u*index;
 if(!ml_launcher_read(api,avatars+0xa7c30+(uintptr_t)avatar_index*0xa7aec,movement,sizeof movement) ||
    !ml_launcher_read(api,row+0x2c,&enabled,1) || enabled>1)return;
 for(unsigned i=0;i<3;i++)if(!(movement[i]>=-2.f && movement[i]<=2.f))return;
 if(api->write(row,movement,sizeof movement)==0 && !enabled){
  enabled=1;
  api->write(row+0x2c,&enabled,1);
 }
}
static uint32_t ml_launcher_find_beacon(const HfApi *api,uintptr_t manager,uint32_t avatar,
                                        const uint32_t loaded[3]){
 struct {uintptr_t slots;uint32_t capacity,empty,multiplier;} map={0};
 if(!ml_launcher_read(api,manager+0x30,&map,20) || !map.capacity ||
    map.capacity>65536 || (map.capacity&(map.capacity-1)))return 0;
 uintptr_t owners=ml_launcher_pointer(api,manager+0x48);
 uintptr_t rows=ml_launcher_pointer(api,manager+0x50);
 if(!owners || !rows)return 0;
 uint32_t entries[64][2];
 for(uint32_t start=0;start<map.capacity;start+=64){
  uint32_t n=map.capacity-start<64?map.capacity-start:64;
  if(!ml_launcher_read(api,map.slots+8u*start,entries,n*sizeof entries[0]))return 0;
  for(uint32_t j=0;j<n;j++){
   uint32_t id=entries[j][0],index=entries[j][1],tuple[4];
   if(!id || id==map.empty || id==ml_launcher_last_beacon || index>=262144 ||
      !ml_launcher_read(api,rows+0x4cu*index,tuple,sizeof tuple) ||
      tuple[3]!=avatar || !ml_launcher_same_words(tuple,loaded,3))continue;
   uintptr_t owner=ml_launcher_pointer(api,owners+8u*index);
   struct {uint64_t resource;uint32_t entity;} beacon;
   if(ml_launcher_read(api,owner,&beacon,12) &&
      beacon.entity==id && beacon.resource==ML_LAUNCHER_BEACON)return id;
  }
 }
 return 0;
}
static int ml_launcher_accept(HfMod *mod,uint32_t beacon,uint32_t avatar,uintptr_t selection,
                              const uint32_t loaded[3]){
 const HfApi *api=HF_API(mod);
 uintptr_t manager=ml_launcher_pointer(api,ml_launcher_beacon_global);
 uint32_t index;
 if(!manager || !ml_launcher_index(api,manager+0x30,beacon,&index))return 0;
 uintptr_t owners=ml_launcher_pointer(api,manager+0x48);
 uintptr_t rows=ml_launcher_pointer(api,manager+0x50);
 uintptr_t replicated=ml_launcher_pointer(api,manager+0x60);
 uintptr_t owner=owners?ml_launcher_pointer(api,owners+8u*index):0;
 struct {uint64_t resource;uint32_t entity;} identity;
 if(!rows || !replicated || !ml_launcher_read(api,owner,&identity,12) ||
    identity.resource!=ML_LAUNCHER_BEACON || identity.entity!=beacon)return 0;
 uint32_t tuple[4];
 if(!ml_launcher_read(api,rows+0x4cu*index,tuple,sizeof tuple) || tuple[3]!=avatar ||
    !ml_launcher_same_words(tuple,loaded,3))return 0;
 uintptr_t address=replicated+0x28u*index+8;
 uint32_t before[5], command[5], current[3];
 if(!ml_launcher_peer || !ml_launcher_read(api,address,before,sizeof before) ||
    !ml_launcher_read(api,selection,current,sizeof current) || !ml_launcher_same_words(loaded,current,3))return 0;
 __builtin_memcpy(command,before,sizeof command);
 __builtin_memcpy(command+2,&ml_launcher_peer,sizeof ml_launcher_peer);
 command[0]=loaded[0];
 command[4]=loaded[1];
 if(api->write(address,command,sizeof command))return 0;
 if(api->write_u32_if(mod,selection,loaded[0],0)){
  uint32_t check[5];
  if(ml_launcher_read(api,address,check,sizeof check) && ml_launcher_same_words(command,check,5))
   api->write(address,before,sizeof before);
  return 0;
 }
 ml_launcher_last_beacon=beacon;
 api->log(mod,"EXOLAB LAUNCHER: handed stock beacon %u to the stratagem controller",beacon);
 return 1;
}
static void ml_launcher_finish(HfMod *mod,float dt){
 if(ml_launcher_throw_wait<=0.f || !ml_launcher_context)return;
 const HfApi *api=HF_API(mod);
 uintptr_t selection=ml_launcher_context+0x2c;
 uint32_t current[3];
 if(!ml_launcher_read(api,selection,current,sizeof current) ||
    !ml_launcher_same_words(current,ml_launcher_selection,3)){
  ml_launcher_throw_wait=0.f;
  return;
 }
 uintptr_t manager=ml_launcher_pointer(api,ml_launcher_beacon_global);
 uint32_t beacon=manager?ml_launcher_find_beacon(api,manager,ml_launcher_avatar,current):0;
 if(beacon && ml_launcher_accept(mod,beacon,ml_launcher_avatar,selection,current)){
  ml_launcher_throw_wait=0.f;
  ml_launcher_selection[0]=0;
  return;
 }
 ml_launcher_throw_wait-=dt;
 if(ml_launcher_throw_wait>0.f)return;
 /* A refused throw or unavailable beacon must release the left arm. */
 if(!api->write_u32_if(mod,selection,current[0],0))ml_launcher_selection[0]=0;
 api->log(mod,"EXOLAB LAUNCHER: throw did not yield a matching beacon; selection cancelled");
}
static uintptr_t ml_launcher_throw(void *context,uint32_t entity,uint32_t action){
 if((uintptr_t)context!=ml_launcher_context || !ml_launcher_mount)
  return ml_launcher_original_throw(context,entity,action);
 if(ml_launcher_throw_wait>0.f)return 0;
 HfMod *mod=ml_launcher_mod;
 const HfApi *api=HF_API(mod);
 uintptr_t selection=ml_launcher_context+0x2c;
 uint32_t loaded[3],sequence;
 if(!ml_launcher_read(api,selection,loaded,sizeof loaded) ||
    !ml_launcher_read(api,ml_launcher_context+0x83c,&sequence,4))return 0;
 if(!loaded[0])return ml_launcher_original_throw(context,entity,action);
 if(loaded[2]!=sequence){
  api->write_u32_if(mod,selection,loaded[0],0);
  return 0;
 }
 __builtin_memcpy(ml_launcher_selection,loaded,sizeof loaded);
 ml_launcher_throw_wait=.35f;
 uintptr_t result=ml_launcher_original_throw(context,entity,action);
 ml_launcher_finish(mod,0.f);
 return result;
}
static void ml_launcher_tick(HfMod *mod,uint32_t state,uint32_t avatar,uint64_t resource,
                             uint32_t mount,int blocked,float dt){
 const HfApi *api=HF_API(mod);
 if(!ml_launcher_beacon_global || !ml_launcher_original_throw)return;
 if(state!=HF_STATE_SHIP && state!=HF_STATE_MISSION){ml_launcher_reset();return;}
 if(!ml_launcher_prepare(mod,resource) || state!=HF_STATE_MISSION)mount=0;
 if(!mount && !ml_launcher_mount)return;
 HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
 uintptr_t avatars=(uintptr_t)hf_global_AvatarManager(mod);
 const HfPlayerManager *players=hf_global_PlayerManager(mod);
 const HfLocalUser *user=hf_global_LocalUser(mod);
 uint64_t peer=0;
 uint32_t player_count=0;
 if(!user || !ml_launcher_read(api,(uintptr_t)&user->peer,&peer,sizeof peer) || !peer ||
    !players || !ml_launcher_read(api,(uintptr_t)&players->count,&player_count,4) || player_count>4){
  ml_launcher_reset();
  return;
 }
 for(unsigned i=0;i<player_count;i++){
  uint64_t row_peer=0;
  uint32_t network=UINT32_MAX;
  const uintptr_t base=(uintptr_t)players;
  if(!ml_launcher_read(api,base+0x2c8u+0x38u*i,&row_peer,8) || row_peer!=peer)continue;
  if(api->entity_of_network && ml_launcher_read(api,base+0x3a8u+0x20u*i,&network,4) && network<0x7fffu){
   const uint32_t resolved=api->entity_of_network(mod,network);
   if(resolved && resolved!=UINT32_MAX)avatar=resolved;
  }
  break;
 }
 uintptr_t avatar_descriptor=avatar && describe?(uintptr_t)describe(avatar):0;
 uint32_t index,count,owner;
 uint64_t avatar_resource=0;
 if(!avatars || !avatar_descriptor || !ml_launcher_read(api,avatar_descriptor,&avatar_resource,8) ||
    avatar_resource!=ML_LAUNCHER_AVATAR ||
    !ml_launcher_index(api,avatars+0xf8,avatar,&index) ||
    !ml_launcher_read(api,avatars+0x68,&count,4) || count>8 || index>=count ||
    ml_launcher_pointer(api,avatars+0x110+8u*index)!=avatar_descriptor){
  ml_launcher_reset();
  return;
 }
 uintptr_t block=avatars+0x53d8b0+(uintptr_t)index*0x1238;
 uintptr_t selection=block+0x8fc;
 uint32_t loaded[3],menu;
 if(!ml_launcher_read(api,block+0x8f8,&owner,4) || owner!=avatar ||
    !ml_launcher_read(api,selection,loaded,sizeof loaded) ||
    !ml_launcher_read(api,block+0xfd8,&menu,4))return;
 int same_avatar=avatar==ml_launcher_avatar && peer==ml_launcher_peer;
 if(loaded[0] && same_avatar && ((mount && (menu&512u)) ||
    (!mount && ml_launcher_same_words(loaded,ml_launcher_selection,3)))){
  if(api->write_u32_if(mod,selection,loaded[0],0)==0)loaded[0]=0;
 }
 if(!same_avatar || mount!=ml_launcher_mount || (menu&512u))ml_launcher_throw_wait=0.f;
 if(mount && !blocked && (menu&512u) && describe)
  ml_launcher_move_during_menu(mod,avatars,index,mount,(uintptr_t)describe(mount));
 if(mount && mount!=ml_launcher_mount)
  api->log(mod,"EXOLAB LAUNCHER: protecting throw control for pilot=%u mech=%u",avatar,mount);
 ml_launcher_avatar=avatar;
 ml_launcher_peer=peer;
 ml_launcher_mount=mount;
 ml_launcher_context=mount?block+0x8d0:0;
 if(ml_launcher_throw_wait>0.f)ml_launcher_finish(mod,dt>0.f?dt:0.f);
 else __builtin_memcpy(ml_launcher_selection,loaded,sizeof loaded);
}

#endif
