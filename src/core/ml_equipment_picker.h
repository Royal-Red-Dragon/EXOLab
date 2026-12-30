#include "ml_equipment_rows.h"

static void ui_draw_options(const HfDraw*d,const HfInput*in,float x,float y,float w,float bottom,const char*kind){
 if(ml_picker.frame!=g_frame_index || ml_picker.slot!=g_slot_index){
  ml_picker=(MlPickerState){-1,-1,g_frame_index,g_slot_index};
  g_equipment_scroll=0;
 }
 int weapon=ml_equal(kind,"weapon");
 const char *stock="";
 if(weapon && ml_is_builtin_frame(g_frames[g_frame_index].id)){
  const char *slot=g_frames[g_frame_index].slot[g_slot_index].id;
  if(ml_equal(slot,"weapon.left_arm"))stock=ML_W_PATRIOT_ROCKET_L;
  if(ml_equal(slot,"weapon.right_arm"))stock=ML_W_PATRIOT_GATLING_R;
 }
 MlPickerRow rows[ML_EQUIPMENT+20];
 int count=ml_picker_rows(rows,kind,weapon && !stock[0]);
 int visible=(int)((bottom-y-22.f)/45.f);
 if(visible<1)return;
 int limit=count>visible?count-visible:0;
 if(in && ui_hot(in,x,y,w,bottom-y)){
  if(in->wheel<0)g_equipment_scroll++;
  if(in->wheel>0)g_equipment_scroll--;
 }
 if(g_equipment_scroll>limit)g_equipment_scroll=limit;
 if(g_equipment_scroll<0)g_equipment_scroll=0;
 const char *choice=g_work.item_ids[g_slot_index];
 for(int i=g_equipment_scroll;i<count && i<g_equipment_scroll+visible;i++){
  MlPickerRow row=rows[i];
  float inset=14.f*row.depth,top=y+(i-g_equipment_scroll)*45.f;
  if(row.type==PICK_EMPTY && row.index==-2){ui_txt(d,x+inset+8,top+22,row.title,13,C_DIM);continue;}
  int header=row.type==PICK_GROUP || row.type==PICK_SUBGROUP;
  int stock_item=row.type==PICK_ITEM && ml_equal(stock,g_equip[row.index].id);
  int selected=0;char title[160];
  if(header){
   selected=(row.type==PICK_GROUP?ml_picker.group:ml_picker.sub)==row.index;
   ml_copy(title,sizeof title,selected?"[-] ":"[+] ");ml_cat(title,sizeof title,row.title);
  }else if(row.type==PICK_ITEM){
   selected=ml_equal(choice,g_equip[row.index].id) || (!choice[0] && (stock_item || ml_equal(g_equip[row.index].id,"somethinglurks.reactor.standard")));
  }else selected=!choice[0] || ml_equal(choice,"none");
  const char *label=header?title:(stock_item?ui_stock_slot_name(g_slot_index):row.title);
  if(ui_button(d,in,x+inset,top,w-inset,41,label,selected)){
   if(header)ml_picker_toggle(&ml_picker,row.type,row.index);
   else ui_choose_item(stock_item?-1:row.index);
   return;
  }
  if(row.type==PICK_ITEM && ui_hot(in,x+inset,top,w-inset,41)){
   const MlEquipment *e=&g_equip[row.index];
   ui_hover_offer(g_button_index,label,e->description,e->kind,row.index,0);
  }
 }
 if(limit)ui_txt(d,x,bottom-7,"MOUSE WHEEL TO BROWSE",12,C_DIM);
}
