#pragma once
static int pad_help;
static void pad_help_draw(const HfDraw*d,const HfInput*in){
 static const char *rows[][2]={
  {"A","Use terminal / select / jump jets or chin gun"},
  {"B","Back / horn"},
  {"Left stick","Menu cursor / movement"},
  {"Right stick","Scroll list / aim"},
  {"Left stick click","Sprint"},
  {"LB / RB","Support utility / auxiliary utility"},
  {"LT / RT","Left / right fire tracking"},
  {"D-pad left / right","Left / right secondary function"},
  {"D-pad up / down","Zoom or scroll"},
  {"X","Reload"},
  {"Y","Toggle optics"},
  {"Editing a name","D-pad cycles letters, A adds, X deletes, Y finishes"}
 };
 float x=d->width*.5f-340,y=d->height*.5f-363;
 ui_rect(d,0,0,d->width,d->height,C_BG,0);
 ui_rect(d,x-25,y-25,730,776,C_PANEL,C_BORDER);
 ui_txt(d,x,y+15,"CONTROLLER   /   XINPUT",25,C_GOLD);
 ui_txt(d,x,y+54,"Use the first connected XInput controller. Native game controls still apply.",15,C_DIM);
 for(int i=0;i<sizeof rows/sizeof rows[0];i++){
  ui_txt(d,x,y+104+i*42,rows[i][0],16,C_GOLD);
  ui_txt(d,x+199,y+104+i*42,rows[i][1],15,C_TEXT);
 }
 if(ui_button(d,in,x+512,y+664,165,48,"BACK",0))pad_help=0;
}
