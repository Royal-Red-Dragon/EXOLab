#ifndef EXOLAB_PLAYER_DEPLOY_H
#define EXOLAB_PLAYER_DEPLOY_H

#include <stdint.h>

typedef struct HfMod HfMod;

enum {
 EXOLAB_SQUAD_SIZE=4, EXOLAB_SCOUT_FRAME=1, EXOLAB_ASSAULT_FRAME=3,
 EXOLAB_SCOUT_POOL=4, EXOLAB_ASSAULT_POOL=2
};
unsigned exolab_scout_registration(void);
unsigned exolab_assault_registration(void);
const char *exolab_scout_registration_issue(unsigned slot,uint64_t *resource);
const char *exolab_assault_registration_issue(unsigned slot,uint64_t *resource);
uint64_t exolab_player_chassis(unsigned frame,unsigned slot);
const char *exolab_frame_label(unsigned frame);
unsigned exolab_chassis_frame(uint64_t resource);
unsigned exolab_chassis_slot(uint64_t resource);
unsigned exolab_local_deploy_slot(void);
unsigned exolab_deploy_frame_index(const char *id);
unsigned exolab_coop_slot_frame(unsigned slot);
unsigned exolab_coop_slot_variant(unsigned slot);
unsigned exolab_bound_slot_frame(unsigned slot);
int exolab_chassis_profile_ready(uint64_t resource);
int exolab_chassis_item(uint64_t resource,const char *slot,char *out,uint32_t cap);
int exolab_instance_item(HfMod *mod,uint32_t entity,const char *slot,char *out,uint32_t cap);

#endif
