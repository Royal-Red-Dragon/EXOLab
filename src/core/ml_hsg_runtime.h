static unsigned hsg_secondary(HfMod *mod,uint32_t hull,uint32_t unit,const uint32_t children[5],unsigned edges,int blocked){
 for(unsigned i=0;i<2;i++){
  MlExpansionArm *a=&ml_expansion_arms[i];
  if(!(edges&(1u<<i)) || a->feed!=MLA_HSG_FEED || a->entity!=children[i])continue;
  edges&=~(1u<<i);
  if(!blocked && hsg_begin(&a->mode,a->reload_remaining>0)){
   a->interlock=1;
   hsg_sound(mod,a,unit,2);
   ml_piledriver_send(mod,hull,a->entity,i,ML_HSG_SWITCH,0);
  }
 }
 return edges;
}
static const char *hsg_label(uint32_t weapon){
 for(int i=0;i<2;i++){
  const MlExpansionArm *a=&ml_expansion_arms[i];
  if(a->entity==weapon && a->feed==MLA_HSG_FEED)
   return a->mode.wait>0.f?"SWITCHING":a->mode.grape?"GRAPESHOT":"CANISTER";
 }
 return "CANISTER";
}
void exolab_hsg_kick(uint32_t unit,unsigned side);
static void hsg_tick(HfMod *mod,const MlSnapshot *s,MlExpansionArm *a,unsigned side,const void *owner,
                    HfWeaponManager *weapons,HfFn_MagazineRounds rounds,int edge,float dt){
 hsg_bank(mod,dt);

 hsg_advance(&a->mode,dt);
 a->interlock=a->mode.wait>0;
 int count=rounds(weapons,a->entity);
 if(count<0 || count>3)return;
 if(a->last_rounds>=0 && count<a->last_rounds){
  a->flash_delay=.08f+dt;
  exolab_hsg_kick(s->unit,side);
  hsg_sound(mod,a,s->unit,0);
  ml_piledriver_send(mod,s->entity,a->entity,side,ML_PILE_FIRE,0);
 }
 if(a->flash_delay>0)a->flash_delay-=dt;
 if(a->flash_delay<=0)hsg_flash_socket(mod,a,count==2?1:count==1?2:0);
 a->last_rounds=count;
 if(a->interlock)return;
 int was=a->reload_remaining>0;
 if(!was){
  float passive=ml_runtime_passives(s->entity,s->unit).reload_mul;
  a->reload_tier=passive<.60f?2:passive<.85f?1:0;
 }
 float scale=ml_piledriver_reload_scale[a->reload_tier];
 ml_expansion_howitzer_reload(mod,a,owner,weapons,rounds,edge,dt,scale);
 if(!was && a->reload_remaining>0){
  a->reload_voice=hsg_sound(mod,a,s->unit,1);
  ml_piledriver_send(mod,s->entity,a->entity,side,ML_PILE_RELOAD,a->reload_tier);
 }
 if(a->reload_remaining>0)hsg_pose(mod,a,side,HSG_SECONDS-a->reload_remaining/scale);
 else if(was){
  hsg_pose(mod,a,side,0);
  hsg_flash_socket(mod,a,0);
  a->last_rounds=rounds(weapons,a->entity);
  if(a->last_rounds==3)a->reload_voice=0;
  else ml_piledriver_stop_reload(a);
 }
}
static int hsg_local_state(uint32_t weapon,uint32_t unit,unsigned *mode,unsigned *shot){
 for(int i=0;i<2;i++){
  MlExpansionArm *a=&ml_expansion_arms[i];
  if(a->entity!=weapon || a->unit!=unit || a->feed!=MLA_HSG_FEED)continue;
  if(a->mode.wait>0 || a->reload_remaining>0)return -1;
  *mode=a->mode.grape;
  *shot=a->last_rounds>0 && a->last_rounds<=3?3-a->last_rounds:0;
  return 1;
 }
 return 0;
}

static void hsg_damage_guard(HfMod *mod,HfDamagePreEvent *ev,void *unused){
 (void)unused;
 if(!ev || ev->cancel || !hsg_ready)return;
 const HfDamageEvent *d=&ev->damage;
 if(!d->target || !d->amount)return;
 const HfApi *api=HF_API(mod);
 uint32_t hull=ml_expansion_chassis;
 uint32_t arms[2]={ml_expansion_arms[0].entity,ml_expansion_arms[1].entity};
 unsigned mask=(ml_expansion_arms[0].feed==MLA_HSG_FEED?1u:0u)|(ml_expansion_arms[1].feed==MLA_HSG_FEED?2u:0u);
 int own=hull && mask && (d->target==hull || d->target==arms[0] || d->target==arms[1]);
 if(!own && ml_coop_role!=HF_SESSION_HOST)return;
 uint32_t dealer=d->dealer<0x7fffu && api->entity_of_network?api->entity_of_network(mod,d->dealer):0;
 int cancel=own && hsg_self_hit(dealer,d->target,hull,arms,mask,d->kind);
 /* On the host a client pilot may own the arm. Require actual parentage. */
 if(!own && dealer && dealer!=UINT32_MAX && (d->kind==0 || d->kind==1 || d->kind==4)){
  MlCombatOwner id;
  uint32_t mounts[5]={0};
  if(ml_combat_owner(mod,dealer,&id) && (id.resource==hsg_resources[0] || id.resource==hsg_resources[1]) &&
     ml_turret_mount_children(mod,d->target,mounts) && (mounts[0]==dealer || mounts[1]==dealer))cancel=1;
 }
 if(cancel)ev->cancel=1;
 static unsigned reports;
 if((cancel || own) && reports++<64)
  api->log(mod,"EXOLAB HSG HIT: target=%u dealer=%u net=%u owner=%u kind=%u amount=%d blocked=%d",d->target,dealer,d->dealer,d->owner,d->kind,d->amount,cancel);
}
