#ifndef EXOLAB_PILEDRIVER_COOP_H
#define EXOLAB_PILEDRIVER_COOP_H

#define ML_PILE_COOP_MESSAGE UINT32_C(0x4558740a)
typedef struct MlPileMessage {
 uint32_t kind,hull,weapon,side,action,reload_tier;
} MlPileMessage;

static struct MlPileReplica {
 MlPileMessage msg;
 MlExpansionArm arm;
 uint64_t pilot;
 uint32_t hull;
 float remaining,seen;
} ml_pile_replicas[EXOLAB_SQUAD_SIZE*2];

static void ml_piledriver_send(HfMod *mod,uint32_t hull,uint32_t weapon,unsigned side,unsigned action,unsigned reload_tier){
 const HfApi *api=HF_API(mod);
 if(ml_coop_role==HF_SESSION_SOLO || !api->send)return;
 HfFn_EntityToNetwork find=hf_fn_EntityToNetwork(mod);
 if(!find)return;
 const MlPileMessage msg={ML_PILE_COOP_MESSAGE,find(hull),find(weapon),side,action,reload_tier};
 if(msg.hull>=0x7fffu || msg.weapon>=0x7fffu)return;
 api->send(mod,ml_coop_role==HF_SESSION_HOST?HF_TO_ALL:HF_TO_HOST,&msg,sizeof msg);
}

static int ml_piledriver_resolve(HfMod *mod,const MlPileMessage *msg,MlSnapshot *s,
                                uint32_t children[5],MlCombatOwner *owner){
 const HfApi *api=HF_API(mod);
 if(!api->entity_of_network)return 0;
 const uint32_t hull=api->entity_of_network(mod,msg->hull);
 const uint32_t weapon=api->entity_of_network(mod,msg->weapon);
 MlTurretEntity identity;
 if(!hull || !weapon || !ml_turret_describe(mod,hf_fn_EntityDescriptor(mod),hull,&identity) ||
    !identity.unit || !exolab_chassis_frame(identity.resource) ||
    !ml_turret_mount_children(mod,hull,children) || children[msg->side]!=weapon ||
    !ml_combat_owner(mod,weapon,owner) || !owner->unit)return 0;
 const int feed=ml_expansion_feed(owner->resource);
 if(feed!=MLA_PILEDRIVER_FEED && feed!=MLA_AMC_FEED && feed!=MLA_HSG_FEED)return 0;
 *s=(MlSnapshot){.entity=hull,.unit=identity.unit};
 return 1;
}

static void ml_piledriver_receive(HfMod *mod,const HfMessageEvent *event){
 if(ml_coop_role==HF_SESSION_SOLO || !event->from || event->bytes!=sizeof(MlPileMessage))return;
 MlPileMessage msg;
 __builtin_memcpy(&msg,event->data,sizeof msg);
 if(msg.kind!=ML_PILE_COOP_MESSAGE || msg.hull>=0x7fffu || msg.weapon>=0x7fffu ||
    msg.side>=2 || msg.reload_tier>=3 || (msg.action!=ML_PILE_FIRE && msg.action!=ML_PILE_RELOAD && msg.action!=ML_HSG_SWITCH))return;
 const HfApi *api=HF_API(mod);
 const int host=ml_coop_role==HF_SESSION_HOST;
 if(!host && !ml_coop_from_host(mod,event->from))return;
 MlSnapshot s;
 uint32_t children[5];
 MlCombatOwner identity;
 if(!ml_piledriver_resolve(mod,&msg,&s,children,&identity) ||
    s.entity==ml_expansion_chassis ||
    (host && !ml_coop_peer_driving(mod,event->from,s.entity)))return;
 struct MlPileReplica *slot=NULL,*available=NULL;
 for(unsigned i=0;i<sizeof ml_pile_replicas/sizeof *ml_pile_replicas;i++){
  struct MlPileReplica *candidate=&ml_pile_replicas[i];
  if(candidate->arm.entity==identity.entity && candidate->arm.unit==identity.unit){
   slot=candidate;
   break;
  }
  if(candidate->remaining<=0.f && (!available || candidate->seen<available->seen))available=candidate;
 }
 const int feed=ml_expansion_feed(identity.resource),amc=feed==MLA_AMC_FEED,hsg=feed==MLA_HSG_FEED;
 if(msg.action==ML_HSG_SWITCH && !hsg)return;
 if(host && slot){
  const float grace=slot->msg.action==ML_PILE_RELOAD?.25f:0.f;
  if((slot->remaining>grace && !(hsg && slot->msg.action==ML_PILE_FIRE)) || (!amc && !hsg && slot->msg.action==msg.action))return;
 }
 if(!slot){
  slot=available;
  if(!slot)return;
 }
 ml_piledriver_stop_reload(&slot->arm);
 *slot=(struct MlPileReplica){.msg=msg,.hull=s.entity,.pilot=host?event->from:0,
                             .arm={.entity=identity.entity,.unit=identity.unit,.feed=feed,.reload_tier=msg.reload_tier,.hsg_side=msg.side},
                             .remaining=amc?(msg.action==ML_PILE_FIRE?.5f:ML_AMC_RELOAD_SECONDS*ml_piledriver_reload_scale[msg.reload_tier]):
                              (msg.action==ML_PILE_FIRE?ML_PILEDRIVER_FIRE_SECONDS:ML_PILEDRIVER_RELOAD_SECONDS*ml_piledriver_reload_scale[msg.reload_tier]),
                             .seen=ml_coop_clock};
 uint32_t voice;
 if(hsg){
  int reload=msg.action==ML_PILE_RELOAD;
  slot->remaining=reload?HSG_SECONDS*ml_piledriver_reload_scale[msg.reload_tier]:msg.action==ML_HSG_SWITCH?HSG_SWITCH:.06f;
  if(reload){slot->arm.reload_remaining=slot->remaining;hsg_pose(mod,&slot->arm,msg.side,0);}
  voice=hsg_sound(mod,&slot->arm,s.unit,msg.action==ML_HSG_SWITCH?2:reload);
 }else if(amc){
  ml_amc_pose(mod,&slot->arm,msg.side,msg.action==ML_PILE_RELOAD,0.f);
  voice=ml_amc_sound(mod,&slot->arm,s.unit,msg.action==ML_PILE_RELOAD);
 }else{
  ml_piledriver_clip(mod,&slot->arm,msg.side,msg.action);
  voice=ml_piledriver_cue(mod,&slot->arm,s.unit,msg.action);
 }
 if(msg.action==ML_PILE_RELOAD)slot->arm.reload_voice=voice;
 if(host && api->send)api->send(mod,HF_TO_ALL,&msg,sizeof msg);
}

static void ml_piledriver_coop_tick(HfMod *mod,uint32_t state,float dt){
 if(state!=HF_STATE_MISSION || ml_coop_role==HF_SESSION_SOLO){
  for(unsigned i=0;i<sizeof ml_pile_replicas/sizeof *ml_pile_replicas;i++)
   ml_piledriver_stop_reload(&ml_pile_replicas[i].arm);
  __builtin_memset(ml_pile_replicas,0,sizeof ml_pile_replicas);
  return;
 }
 if(!(dt>0.f && dt<=.3f))return;
 for(unsigned i=0;i<sizeof ml_pile_replicas/sizeof *ml_pile_replicas;i++){
  struct MlPileReplica *slot=&ml_pile_replicas[i];
  if(!slot->arm.entity)continue;
  MlSnapshot s;
  uint32_t children[5];
  MlCombatOwner identity;
  if(slot->hull==ml_expansion_chassis || !ml_piledriver_resolve(mod,&slot->msg,&s,children,&identity) ||
     identity.entity!=slot->arm.entity || identity.unit!=slot->arm.unit || s.entity!=slot->hull){
   ml_piledriver_stop_reload(&slot->arm);
   *slot=(struct MlPileReplica){0};
   continue;
  }
  const unsigned action=slot->msg.action,side=slot->msg.side;
  const int active=slot->remaining>0.f;
  if(active)slot->remaining-=dt;
  if(slot->arm.feed==MLA_HSG_FEED){
   if(active && action==ML_PILE_RELOAD){
    float scale=ml_piledriver_reload_scale[slot->arm.reload_tier];
    hsg_pose(mod,&slot->arm,side,slot->remaining>0?HSG_SECONDS-slot->remaining/scale:0.f);
    slot->arm.reload_remaining=slot->remaining;
    if(slot->remaining<=0)slot->arm.reload_voice=0;
   }
   continue;
  }
  if(slot->arm.feed==MLA_AMC_FEED){
   if(active){
    const int reload=action==ML_PILE_RELOAD;
    const float duration=reload?ML_AMC_RELOAD_SECONDS:.5f;
    const float scale=reload?ml_piledriver_reload_scale[slot->arm.reload_tier]:1.f;
    ml_amc_pose(mod,&slot->arm,side,reload,duration-slot->remaining/scale);
    if(reload && slot->remaining<=0.f)slot->arm.reload_voice=0;
   }
   continue;
  }
  if(slot->arm.sampled_pose && (active || action==ML_PILE_FIRE)){
   const float duration=action==ML_PILE_FIRE?ML_PILEDRIVER_FIRE_SECONDS:ML_PILEDRIVER_RELOAD_SECONDS;
   const float scale=action==ML_PILE_FIRE?1.f:ml_piledriver_reload_scale[slot->arm.reload_tier];
   ml_piledriver_pose(mod,&slot->arm,side,action,duration-slot->remaining/scale);
  }
  if(!active || slot->remaining>0.f)continue;
  if(action==ML_PILE_RELOAD){
   slot->arm.reload_voice=0;
   ml_piledriver_clip(mod,&slot->arm,side,ML_PILE_IDLE);
  }else if(slot->pilot && ml_coop_role==HF_SESSION_HOST && ml_coop_peer_driving(mod,slot->pilot,s.entity)){
   const uint32_t owner=exolab_helldiver_avatar_for_peer(slot->pilot);
   ml_piledriver_contact(mod,&s,children,&slot->arm,side,slot->pilot,owner?owner:s.entity);
  }
 }
}
#endif

