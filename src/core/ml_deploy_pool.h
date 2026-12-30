#ifndef EXOLAB_DEPLOY_POOL_H
#define EXOLAB_DEPLOY_POOL_H

#include "ml_deploy_roster.h"

typedef struct MlCoopDeployment {
 MlDeployRoster roster;
 uint32_t profile_tags[EXOLAB_SQUAD_SIZE];
 uint8_t frames[EXOLAB_SQUAD_SIZE],variants[EXOLAB_SQUAD_SIZE],locked,reserved[7];
} MlCoopDeployment;

/* A solo drop owns seat one. Publish its real peer when the session opens. */
static int ml_deploy_rebind_solo_host(MlCoopDeployment *selection,MlDeployRoster *roster,uint64_t host){
 if(!host || !selection->locked || !ml_deploy_roster_is_solo(roster) ||
    !ml_deploy_roster_is_solo(&selection->roster))return 0;
 roster->peers[0]=selection->roster.peers[0]=host;
 return 1;
}

static unsigned ml_deploy_capacity(unsigned frame){
 if(frame==EXOLAB_SCOUT_FRAME)return EXOLAB_SCOUT_POOL;
 if(frame==EXOLAB_ASSAULT_FRAME)return EXOLAB_ASSAULT_POOL;
 return 0;
}

static int ml_deploy_selection_valid(const MlCoopDeployment *selection){
 unsigned taken[EXOLAB_ASSAULT_FRAME+1]={0};
 if(selection->locked>1)return 0;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  const unsigned frame=selection->frames[i],variant=selection->variants[i];
  const unsigned capacity=ml_deploy_capacity(frame);
  if(frame && (!capacity || !selection->profile_tags[i] || !selection->roster.peers[i]))return 0;
  if(!variant)continue;
  if(variant>capacity || (taken[frame]&(1u<<variant)))return 0;
  taken[frame]|=1u<<variant;
 }
 return 1;
}

/* Extend a frozen mission without moving seats or reassigning live chassis. */
static unsigned ml_deploy_join(MlCoopDeployment *d,uint64_t peer,unsigned frame,uint32_t tag){
 unsigned capacity=ml_deploy_capacity(frame);
 if(!peer || !capacity || !tag || !d->locked)return 0;
 unsigned seat=ml_deploy_slot(&d->roster,peer);
 if(seat && d->frames[seat-1u])return 0;
 if(!seat)for(unsigned i=1;i<EXOLAB_SQUAD_SIZE;i++)if(!d->roster.peers[i]){seat=i+1u;break;}
 if(!seat)return 0;
 unsigned used=0;
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++)if(d->frames[i]==frame)used|=1u<<d->variants[i];
 unsigned variant=1;
 while(variant<=capacity && (used&(1u<<variant)))++variant;
 d->roster.peers[seat-1u]=peer;
 d->frames[seat-1u]=frame;
 d->variants[seat-1u]=variant<=capacity?variant:0;
 d->profile_tags[seat-1u]=tag;
 return seat;
}
static void ml_deploy_reserve(MlCoopDeployment *next,const MlCoopDeployment *previous){
 unsigned taken[EXOLAB_ASSAULT_FRAME+1]={0};
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  const unsigned frame=next->frames[i],variant=previous->variants[i];
  if(!next->roster.peers[i] || next->roster.peers[i]!=previous->roster.peers[i] ||
     frame!=previous->frames[i] || !variant || variant>ml_deploy_capacity(frame))continue;
  next->variants[i]=(uint8_t)variant;
  taken[frame]|=1u<<variant;
 }
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  const unsigned frame=next->frames[i],capacity=ml_deploy_capacity(frame);
  if(next->variants[i] || !next->roster.peers[i])continue;
  for(unsigned variant=1;variant<=capacity;variant++){
   if(taken[frame]&(1u<<variant))continue;
   next->variants[i]=(uint8_t)variant;
   taken[frame]|=1u<<variant;
   break;
  }
 }
}
#endif
