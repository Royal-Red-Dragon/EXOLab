/* Visible equipment rows are built before input is handled so opening a group
   cannot activate a newly exposed component on the same click. */
enum { PICK_GROUP, PICK_SUBGROUP, PICK_ITEM, PICK_EMPTY };
typedef struct { int type, index, depth; const char *title; } MlPickerRow;
typedef struct { int group, sub, frame, slot; } MlPickerState;
static MlPickerState ml_picker={-1,-1,-1,-1};

static const struct MlWeaponGroup {
 const char *key,*name;
 int count;
 const char *keys[4],*names[4];
} ml_weapon_groups[]={
 {"ballistic","Ballistic",4,{"light","medium","heavy","anti-tank"},{"Light","Medium","Heavy","Anti-Tank"}},
 {"launchers","Launchers",2,{"guided","unguided"},{"Guided","Unguided"}},
 {"energy","Energy",3,{"laser","plasma","exotic"},{"Laser","Plasma","Exotic"}},
 {"projectors","Projectors",0}, {"miscellaneous","Miscellaneous",0}
};
static int ml_weapon_group(const MlEquipment *item){
 for(int g=0;g<4;g++)if(ml_equal(item->category,ml_weapon_groups[g].key))return g;
 return 4;
}
static int ml_weapon_subgroup(const MlEquipment *item,int group){
 const struct MlWeaponGroup *g=&ml_weapon_groups[group];
 if(group==0 && !ml_equal(item->id,"somethinglurks.weapon.libertas-left") &&
    !ml_equal(item->id,"somethinglurks.weapon.libertas-right")){
  const MlArmStat *stats=ml_stats_arm(item->id);
  if(stats && stats->known && stats->penetration){
   unsigned ap=stats->penetration;
   return ap<=2?0:ap==3?1:ap==4?2:3;
  }
 }
 for(int i=0;i<g->count;i++)if(ml_equal(item->subcategory,g->keys[i]))return i;
 return -1;
}
static void ml_picker_toggle(MlPickerState *state,int type,int index){
 if(type==PICK_GROUP){
  state->group=state->group==index?-1:index;
  state->sub=-1;
 }else if(type==PICK_SUBGROUP){
  state->sub=state->sub==index?-1:index;
 }
}
static int ml_picker_rows(MlPickerRow *rows,const char *kind,int generic_stock){
 int weapon=ml_equal(kind,"weapon"), passive=ml_equal(kind,"passive");
 int groups[ML_EQUIPMENT],subs[ML_EQUIPMENT],count=0;
 if(generic_stock || (!weapon && !ml_equal(kind,"reactor")))
  rows[count++]=(MlPickerRow){PICK_EMPTY,-1,0,generic_stock?ui_stock_slot_name(g_slot_index):"Empty / Uninstalled"};
 for(int i=0;i<g_equip_count;i++){
  groups[i]=-1;subs[i]=-1;
  if(!ui_item_compatible(i,kind))continue;
  if(weapon){groups[i]=ml_weapon_group(&g_equip[i]);subs[i]=ml_weapon_subgroup(&g_equip[i],groups[i]);}
  else if(passive)groups[i]=ui_passive_group(&g_equip[i]);
  else rows[count++]=(MlPickerRow){PICK_ITEM,i,0,g_equip[i].name};
 }
 if(!weapon && !passive)return count;
 int total=weapon?5:8;
 for(int group=0;group<total;group++){
  if(passive){
   int i=0;while(i<g_equip_count && groups[i]!=group)i++;
   if(i==g_equip_count)continue;
  }
  rows[count++]=(MlPickerRow){PICK_GROUP,group,0,weapon?ml_weapon_groups[group].name:ui_passive_group_title(group)};
  if(ml_picker.group!=group)continue;
  int nsub=weapon?ml_weapon_groups[group].count:0;
  for(int sub=-1;sub<nsub;sub++){
   if(sub>=0){
    rows[count++]=(MlPickerRow){PICK_SUBGROUP,sub,1,ml_weapon_groups[group].names[sub]};
    if(ml_picker.sub!=sub)continue;
   }
   int begin=count;
   for(int i=0;i<g_equip_count;i++)if(groups[i]==group && subs[i]==sub)
    rows[count++]=(MlPickerRow){PICK_ITEM,i,sub<0?1:2,g_equip[i].name};
   if(begin==count && (sub>=0 || !nsub))
    rows[count++]=(MlPickerRow){PICK_EMPTY,-2,sub<0?1:2,"No compatible equipment"};
  }
 }
 return count;
}
