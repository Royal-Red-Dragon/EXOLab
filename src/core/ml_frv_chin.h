#ifndef ML_FRV_CHIN_H
#define ML_FRV_CHIN_H
#include "ml_support_api.h"
#define ML_FRV_CHIN_SOCKET UINT32_C(0x53ee3d71)

int exolab_frv_chin_init(const HfApi *,HfMod *);
HfRef exolab_frv_chin_resource(void);
HfRef exolab_frv_chin_available(void);
int exolab_frv_chin_mount(uint32_t chassis,MlSupportMount *mount);
int exolab_frv_chin_peer(uint64_t peer,uint32_t chassis);
void exolab_frv_chin_pilot(uint32_t chassis,int held,float dt);
void exolab_frv_chin_observe(uint32_t chassis);
int exolab_frv_chin_muzzle(const MlSupportMount *mount,float pose[16]);
int32_t exolab_frv_chin_ammo(uint32_t chassis,uint32_t chassis_unit);
int exolab_utility_aim(HfMod *,uint32_t,float[3],float[3]);
int exolab_chin_converge(HfMod *,const MlSupportMount *,float[3],float[3]);

#endif
