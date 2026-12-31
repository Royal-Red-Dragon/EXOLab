#ifndef ML_COOP_CREW_H
#define ML_COOP_CREW_H

#include <stdint.h>

enum {
 ML_CREW_HORN=1,ML_CREW_CHIN=2,ML_CREW_SHOT=4,
 ML_CREW_GLADIUS_LEFT=8,ML_CREW_GLADIUS_RIGHT=16,ML_CREW_GAIT=32,ML_CREW_STRIDE_MASK=0xff00
};
typedef struct MlCrewPose {
 uint32_t flags;
 float yaw,pitch;
 uint32_t shots;
 float gait,walk_gait;
} MlCrewPose;
int exolab_chin_crew_pose(uint32_t unit,MlCrewPose *pose);
int exolab_coop_crew_remote(HfMod *mod,unsigned index,uint32_t *unit,MlCrewPose *pose);

#endif
