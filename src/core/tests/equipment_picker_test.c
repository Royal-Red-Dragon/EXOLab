#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
#include <assert.h>
#include <stdio.h>
static int g_active_profile=-1;
#include "../ml_catalog.h"
static int g_slot_index,arm_side=1;
typedef struct { int known; unsigned penetration; } MlArmStat;
static MlArmStat sample;
static const MlArmStat *ml_stats_arm(const char *id){(void)id;return &sample;}
static const char *ui_stock_slot_name(int slot){(void)slot;return "Stock";}
static int ui_passive_group(const MlEquipment *e){(void)e;return 0;}
static const char *ui_passive_group_title(int g){(void)g;return "Reactor";}
static int ui_item_compatible(int i,const char *kind){
 return ml_equal(g_equip[i].kind,kind) && (g_equip[i].mount_mask&arm_side);
}
#include "../ml_equipment_rows.h"
int main(int argc,char **argv){
 assert(argc==2);FILE *f=fopen(argv[1],"rb");assert(f);
 size_t bytes=fread(g_read_buffer,1,sizeof g_read_buffer-1,f);fclose(f);
 assert(ml_catalog_read(g_read_buffer,(int)bytes,"somethinglurks.mech-lab"));
 MlPickerRow rows[ML_EQUIPMENT+20];
 assert(ml_picker_rows(rows,"weapon",0)==5);
 for(arm_side=1;arm_side<=2;arm_side++){
  int seen[ML_EQUIPMENT]={0};
  for(int group=0;group<5;group++){
   ml_picker_toggle(&ml_picker,PICK_GROUP,group);assert(ml_picker.group==group && ml_picker.sub==-1);
   int nsub=ml_weapon_groups[group].count;
   for(int sub=0;sub<(nsub?nsub:1);sub++){
    if(nsub)ml_picker_toggle(&ml_picker,PICK_SUBGROUP,sub);
    int n=ml_picker_rows(rows,"weapon",0);
    for(int j=0;j<n;j++)if(rows[j].type==PICK_ITEM){
     int i=rows[j].index;assert(ui_item_compatible(i,"weapon"));
     assert(ml_weapon_group(&g_equip[i])==group);seen[i]++;
    }
   }
  }
  ml_picker_toggle(&ml_picker,PICK_GROUP,4);assert(ml_picker.group==-1);
  for(int i=0;i<g_equip_count;i++)assert(seen[i]==!!ui_item_compatible(i,"weapon"));
 }
 MlEquipment ballistic={0};ml_copy(ballistic.category,sizeof ballistic.category,"ballistic");
 ml_copy(ballistic.subcategory,sizeof ballistic.subcategory,"medium");
 assert(ml_weapon_subgroup(&ballistic,0)==1);
 sample.known=1;
 for(unsigned ap=2;ap<=6;ap++){
  sample.penetration=ap;assert(ml_weapon_subgroup(&ballistic,0)==(ap>=5?3:(int)ap-2));
 }
 ml_picker_toggle(&ml_picker,PICK_GROUP,1);ml_picker_toggle(&ml_picker,PICK_SUBGROUP,0);
 ml_picker_toggle(&ml_picker,PICK_SUBGROUP,0);assert(ml_picker.group==1 && ml_picker.sub==-1);
 return 0;
}
