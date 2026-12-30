#ifndef ML_DEPLOY_ROSTER_H
#define ML_DEPLOY_ROSTER_H

#include "ml_player_deploy.h"

typedef struct MlDeployRoster {
 uint64_t peers[EXOLAB_SQUAD_SIZE];
} MlDeployRoster;

#define ML_DEPLOY_SOLO_PEER UINT64_C(1)

static int ml_deploy_roster_is_solo(const MlDeployRoster *roster){
 if(roster->peers[0]!=ML_DEPLOY_SOLO_PEER)return 0;
 for(unsigned i=1;i<EXOLAB_SQUAD_SIZE;i++)
  if(roster->peers[i])return 0;
 return 1;
}

static unsigned ml_deploy_slot(const MlDeployRoster *roster,uint64_t peer){
 if(peer)for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++)
  if(roster->peers[i]==peer)return i+1u;
 return 0;
}

/* Keep seats for continuing players even when the game's player rows move. */
static MlDeployRoster ml_deploy_roster_refresh(MlDeployRoster previous,const MlDeployRoster *present,uint64_t host){
 MlDeployRoster next={.peers={host}};
 for(unsigned i=1;i<EXOLAB_SQUAD_SIZE;i++){
  uint64_t peer=previous.peers[i];
  if(peer!=host && ml_deploy_slot(present,peer))next.peers[i]=peer;
 }
 for(unsigned i=0;i<EXOLAB_SQUAD_SIZE;i++){
  uint64_t peer=present->peers[i];
  if(!peer || ml_deploy_slot(&next,peer))continue;
  for(unsigned slot=1;slot<EXOLAB_SQUAD_SIZE;slot++)if(!next.peers[slot]){
   next.peers[slot]=peer;
   break;
  }
 }
 return next;
}

#endif
