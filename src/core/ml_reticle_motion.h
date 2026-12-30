static unsigned rt_motion(HfMod*mod,const MlCombatOwner*owner,unsigned side,unsigned kind){
 if(kind==RT_PLASMA){
  for(int i=0;i<65;i++){
   const MlPlasmaArm *p=&ml_plasma_arms[i][side];
   if(p->entity==owner->entity && p->unit==owner->unit && p->charging)return 1;
  }
 }
 const MlExpansionArm*a=&ml_expansion_arms[side];
 if(a->entity!=owner->entity || a->unit!=owner->unit)return 0;
 if(kind==RT_CAN){
  return ml_prefs().animate?rt_grape_weight(&a->mode):(a->mode.grape?1000u:0u);
 }
 if(kind==RT_RAIL && a->held && a->charge_seconds>0){
  const HfWeaponCharge *charge=hf_record(mod,owner->resource,HfWeaponCharge);
  float full=(charge?charge->level_2:1.1f)*ml_expansion_charge_scale;
  if(full>.01f)return a->charge_seconds>=full?9:(unsigned)(9*a->charge_seconds/full);
 }
 return 0;
}
