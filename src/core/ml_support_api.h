#ifndef ML_SUPPORT_API_H
#define ML_SUPPORT_API_H
#include <stdint.h>

#define ML_SUPPORT_ABI 1u
enum {
 ML_SUPPORT_WAITING=1, ML_SUPPORT_READY, ML_SUPPORT_FIRING, ML_SUPPORT_EMPTY,
 ML_SUPPORT_VALIDATION_FAILED, ML_SUPPORT_MOUNT_MISSING, ML_SUPPORT_AIM_UNAVAILABLE,
 ML_SUPPORT_AUTHORITY_PENDING, ML_SUPPORT_TRIGGER_UNAVAILABLE
};

typedef struct MlSupportMount {
 uint32_t chassis, chassis_unit, network, weapon, weapon_unit;
} MlSupportMount;

typedef struct MlSupportRegistration {
 uint32_t size;
 const char *equipment_id;
 uint64_t (*resource)(void);
 unsigned (*tick)(const MlSupportMount *mount,int held,float dt);
} MlSupportRegistration;

typedef struct MlSupportApi {
 uint32_t size,abi;
 int (*register_utility)(const MlSupportRegistration *registration);
 int (*get_mount)(uint32_t chassis,MlSupportMount *out);
 int (*place)(const MlSupportMount *mount);
 int (*socket_pose)(uint32_t chassis_unit,float pose[16]);
 int (*aim)(uint32_t chassis,float position[3],float direction[3]);
 int (*peer_driving)(uint64_t peer,uint32_t chassis);
} MlSupportApi;
#endif
