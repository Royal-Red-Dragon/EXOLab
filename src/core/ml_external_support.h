#ifndef ML_EXTERNAL_SUPPORT_H
#define ML_EXTERNAL_SUPPORT_H

#include "ml_support_api.h"
#include "ml_frv_chin.h"

static MlSupportRegistration ml_external_support;
static char ml_external_support_id[96],ml_external_support_label[72];
static uint32_t ml_external_support_status;
int exolab_instance_item(HfMod *,uint32_t,const char *,char *,uint32_t);
int exolab_rig_place_turret(HfMod *,uint32_t,uint32_t,uint32_t);
int exolab_rig_socket_pose(HfMod *,uint32_t,uint32_t,float[16]);
int exolab_utility_aim(HfMod *,uint32_t,float[3],float[3]);

static int ml_support_register(const MlSupportRegistration *registration){
 if(!registration || registration->size!=sizeof *registration || !registration->equipment_id ||
    !registration->resource || !registration->tick)return 0;
 if(ml_external_support.tick)return ml_external_support.tick==registration->tick &&
    ml_equal(ml_external_support_id,registration->equipment_id);
 int item=0;
 while(item<g_equip_count && !ml_equal(g_equip[item].id,registration->equipment_id))item++;
 if(item==g_equip_count || !ml_equal(g_equip[item].kind,"utility"))return 0;
 ml_copy(ml_external_support_label,sizeof ml_external_support_label,g_equip[item].name);
 ml_copy(ml_external_support_id,sizeof ml_external_support_id,registration->equipment_id);
 ml_external_support=*registration;
 ml_external_support.equipment_id=ml_external_support_id;
 return 1;
}

uint64_t exolab_external_support_resource(const char *equipment_id){
 return ml_external_support.resource && ml_equal(equipment_id,ml_external_support_id)?
        ml_external_support.resource():0;
}

static int ml_support_get_mount(uint32_t chassis,MlSupportMount *out){
 *out=(MlSupportMount){0};
 if(!chassis || !ml_external_support.tick)return 0;
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(g_mod);
 MlTurretEntity hull;
 if(!ml_turret_describe(g_mod,lookup,chassis,&hull) || !hull.unit ||
    !exolab_chassis_frame(hull.resource))return 0;
 MlSupportMount mount={.chassis=chassis,.chassis_unit=hull.unit,.network=hull.network};
 const uint64_t resource=ml_external_support.resource();
 uint32_t children[5];
 if(resource && ml_turret_mount_children(g_mod,chassis,children))
  for(unsigned i=2;i<5;i++){
   MlTurretEntity weapon;
   if(ml_turret_describe(g_mod,lookup,children[i],&weapon) && weapon.resource==resource){
    mount.weapon=weapon.entity;mount.weapon_unit=weapon.unit;
    *out=mount;
    return 1;
   }
  }
 char item[96];
 if(!exolab_instance_item(g_mod,chassis,"utility.1",item,sizeof item) ||
    !ml_equal(item,ml_external_support_id))return 0;
 *out=mount;
 return 1;
}

static int ml_support_place_live(const MlSupportMount *mount,MlTurretChassis *tracked){
 if(tracked && tracked->support_hull_unit==mount->chassis_unit &&
    tracked->support_weapon_unit==mount->weapon_unit)return 1;
 if(!exolab_rig_place_turret(g_mod,mount->chassis_unit,mount->weapon_unit,ML_SOCKET_RIGHT))return 0;
 if(tracked){
  tracked->support_hull_unit=mount->chassis_unit;
  tracked->support_weapon_unit=mount->weapon_unit;
 }
 HF_API(g_mod)->log(g_mod,"EXOLAB SUPPORT: placed replicated mount hull=%u net=%u weapon=%u",
                   mount->chassis,mount->network,mount->weapon);
 return 1;
}

static int ml_support_place(const MlSupportMount *mount){
 MlSupportMount current;
 if(!mount || !mount->weapon_unit || !ml_support_get_mount(mount->chassis,&current) ||
    current.weapon!=mount->weapon || current.weapon_unit!=mount->weapon_unit ||
    current.chassis_unit!=mount->chassis_unit || current.network!=mount->network)return 0;
 for(unsigned i=0;i<sizeof ml_turret_chassis/sizeof *ml_turret_chassis;i++){
  MlTurretChassis *tracked=&ml_turret_chassis[i];
  if(tracked->entity==current.chassis && tracked->network==current.network)
   return ml_support_place_live(&current,tracked);
 }
 return ml_support_place_live(&current,NULL);
}
static int ml_support_socket(uint32_t unit,float pose[16]){
 return exolab_rig_socket_pose(g_mod,unit,ML_SOCKET_RIGHT,pose);
}
static int ml_support_aim(uint32_t chassis,float position[3],float direction[3]){
 return exolab_utility_aim(g_mod,chassis,position,direction);
}
static int ml_support_peer_driving(uint64_t peer,uint32_t chassis){
 return ml_coop_peer_driving(g_mod,peer,chassis);
}

int exolab_frv_chin_mount(uint32_t chassis,MlSupportMount *out){
 HfFn_EntityDescriptor lookup=hf_fn_EntityDescriptor(g_mod);
 MlTurretEntity hull;
 const HfRef resource=exolab_frv_chin_resource();
 if(!resource || !ml_turret_describe(g_mod,lookup,chassis,&hull) || !hull.unit ||
    exolab_chassis_frame(hull.resource)!=EXOLAB_ASSAULT_FRAME)return 0;
 *out=(MlSupportMount){.chassis=chassis,.chassis_unit=hull.unit,.network=hull.network};
 uint32_t children[5];
 if(ml_turret_mount_children(g_mod,chassis,children))
  for(unsigned i=2;i<5;i++){
   MlTurretEntity gun;
   if(ml_turret_describe(g_mod,lookup,children[i],&gun) && gun.resource==resource && gun.unit){
    out->weapon=gun.entity;
    out->weapon_unit=gun.unit;
    break;
   }
  }
 return 1;
}
int exolab_frv_chin_peer(uint64_t peer,uint32_t chassis){
 return ml_support_peer_driving(peer,chassis);
}

ML_EXPORT const MlSupportApi *mechlab_get_support_api(uint32_t abi){
 static const MlSupportApi api={sizeof api,ML_SUPPORT_ABI,ml_support_register,ml_support_get_mount,
                               ml_support_place,ml_support_socket,ml_support_aim,ml_support_peer_driving};
 return abi==ML_SUPPORT_ABI?&api:NULL;
}

static void ml_external_support_tick(uint32_t chassis,int held,float dt){
 MlSupportMount mount;
 const int selected=ml_support_get_mount(chassis,&mount);
 const unsigned status=ml_external_support.tick?
                       ml_external_support.tick(selected?&mount:NULL,selected && held,dt):0;
 __atomic_store_n(&ml_external_support_status,selected?status:0,__ATOMIC_RELEASE);
}

static void ml_external_support_observe(uint32_t piloted){
 if(!ml_external_support.tick)return;
 for(unsigned i=0;i<sizeof ml_turret_chassis/sizeof *ml_turret_chassis;i++){
  MlTurretChassis *tracked=&ml_turret_chassis[i];
  MlSupportMount mount;
  if(!tracked->entity || !ml_support_get_mount(tracked->entity,&mount) ||
     mount.network!=tracked->network)continue;
  if(tracked->entity==piloted && !mount.weapon && !tracked->support_missing_reported){
   tracked->support_missing_reported=1;
   HF_API(g_mod)->log(g_mod,"EXOLAB SUPPORT: selected mount has no local child hull=%u net=%u",
                     mount.chassis,mount.network);
  }
  if(mount.weapon_unit)ml_support_place_live(&mount,tracked);
 }
}
static void ml_frv_chin_observe(void){
 if(!exolab_frv_chin_available())return;
 for(unsigned i=0;i<sizeof ml_turret_chassis/sizeof *ml_turret_chassis;i++){
  const MlTurretChassis *tracked=&ml_turret_chassis[i];
  if(tracked->entity && exolab_chassis_frame(tracked->resource)==EXOLAB_ASSAULT_FRAME)
   exolab_frv_chin_observe(tracked->entity);
 }
}
#endif
