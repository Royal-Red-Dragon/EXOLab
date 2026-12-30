#pragma once
#define ML_BUNDLED_COUNT (sizeof ml_bundled_arm_ids/sizeof ml_bundled_arm_ids[0])
static const char *ml_provider_errors[ML_BUNDLED_COUNT];
static const char *ml_provider_reason(unsigned i){
 const char *why=__atomic_load_n(&ml_provider_errors[i],__ATOMIC_ACQUIRE);
 if(why)return why;
 return i<2?"Ballista mount pending. Check Patriot and Spear registrations.":
        i<4?"Drumbeat mount pending. Check Bastion and Emancipator registrations.":
        "Swarm mount pending. Check Wasp and Patriot registrations.";
}
/* Internal providers only. Messages are static strings, safe for the render thread. */
void exolab_arm_problem(const char *id,const char *reason){
 for(unsigned i=0;i<ML_BUNDLED_COUNT;i++)if(ml_equal(id,ml_bundled_arm_ids[i])){
  __atomic_store_n(&ml_provider_errors[i],reason,__ATOMIC_RELEASE);
  if(reason)ml_unpublish_external(id);
  return;
 }
}
static const char *ml_arm_problem(const char *id,unsigned side){
 if(!id || !*id || ml_equal(id,"none"))id=side==ML_W_POSITION_LEFT?ML_W_PATRIOT_ROCKET_L:ML_W_PATRIOT_GATLING_R;
 const uint64_t mask=__atomic_load_n(&ml_arsenal_unavailable,__ATOMIC_ACQUIRE);
 if(!(mask>>63))return "Weapon registration is still pending.";
 for(unsigned i=0;i<MLA_COUNT;i++)if(ml_equal(id,ml_arsenal[i].id)){
  if(!ML_ENABLE_TESLA && ml_arsenal[i].ammo_type==MLA_TESLA_FEED)return "Tesla is disabled in this build. Select a different arm.";
  if(!(ml_arsenal[i].position&side))return "This weapon belongs on the opposite arm.";
  if(!(mask&(UINT64_C(1)<<i)))return NULL;
  const char *why=__atomic_load_n(&ml_arsenal_issues[i],__ATOMIC_ACQUIRE);
  return why?why:"Weapon registration incomplete.";
 }
 for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,id)){
  unsigned assigned=__atomic_load_n(&ml_external_masks[i],__ATOMIC_ACQUIRE);
  if(assigned)return assigned&side?NULL:"This weapon belongs on the opposite arm.";
  break;
 }
 for(unsigned i=0;i<ML_BUNDLED_COUNT;i++)if(ml_equal(id,ml_bundled_arm_ids[i]))return ml_provider_reason(i);
 return "Weapon provider missing or not registered. Check the add-on and saved profile.";
}
static const char *ml_profile_arm_problem(const MlProfile *p,unsigned *bad){
 if(bad)*bad=0;
 if(!p)return "Missing profile.";
 for(int f=0;f<g_frame_count;f++)if(ml_equal(g_frames[f].id,p->frame_id)){
  unsigned seen=0;
  for(int j=0;j<g_frames[f].slots;j++){
   const char *slot=g_frames[f].slot[j].id;
   unsigned side=ml_equal(slot,"weapon.left_arm")?ML_W_POSITION_LEFT:
                 ml_equal(slot,"weapon.right_arm")?ML_W_POSITION_RIGHT:0;
   if(!side)continue;
   seen|=side;
   const char *why=ml_arm_problem(p->item_ids[j],side);
   if(why){if(bad)*bad=side;return why;}
  }
  return seen==(ML_W_POSITION_LEFT|ML_W_POSITION_RIGHT)?NULL:"Incomplete weapon slot layout.";
 }
 return "Frame definition missing.";
}
