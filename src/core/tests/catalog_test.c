/* Non-game validation for native JSON catalog parser. */
#define __declspec(x)
#define __stdcall
#include "../sdk/hellforge_mod.h"
static int g_active_profile=-1;
#include "../ml_catalog.h"
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
/* Not used by this test: allow eliminating file functions at link. */
int main(int argc,char**argv){
 assert(argc==2);
 FILE*f=fopen(argv[1],"rb");assert(f);
 size_t n=fread(g_read_buffer,1,sizeof g_read_buffer-1,f);fclose(f);
 assert(n>0);g_read_buffer[n]=0;
 assert(ml_catalog_read(g_read_buffer,(int)n,"somethinglurks.mech-lab"));
 assert(g_frame_count==2);
 assert(g_equip_count==121);
 int fuel_system=0,incendiary=0;
 for(int k=0;k<g_equip_count;k++){
  if(ml_equal(g_equip[k].id,"somethinglurks.passive.fuel-system")){
   assert(ml_equal(g_equip[k].kind,"passive"));
   fuel_system++;
  }
  if(ml_equal(g_equip[k].id,"somethinglurks.utility.incendiary-fumigator")){
   assert(ml_equal(g_equip[k].kind,"utility") && ml_equal(g_equip[k].category,"support"));
   incendiary++;
  }
 }
 assert(fuel_system==1 && incendiary==1);
 int smoke_count=0, launcher_count=0, auto_count=0;
 for(int k=0;k<g_equip_count;k++)if(ml_equal(g_equip[k].id,"somethinglurks.utility.smoke-launchers")){
  smoke_count++;assert(ml_equal(g_equip[k].kind,"utility"));
  assert(ml_equal(g_equip[k].category,"auxiliary"));
 }
 for(int k=0;k<g_equip_count;k++)if(ml_equal(g_equip[k].id,"somethinglurks.utility.exo-stratagem-launcher")){
  launcher_count++;assert(ml_equal(g_equip[k].kind,"utility"));
  assert(ml_equal(g_equip[k].category,"support"));
 }
 for(int k=0;k<g_equip_count;k++)if(ml_equal(g_equip[k].id,"somethinglurks.utility.auto-defense-turret")){
  auto_count++;assert(ml_equal(g_equip[k].kind,"utility"));
  assert(ml_equal(g_equip[k].category,"support"));
 }
 assert(smoke_count==1&&launcher_count==1&&auto_count==1);
 int uplink_count=0;
 for(int k=0;k<g_equip_count;k++)if(ml_equal(g_equip[k].id,"somethinglurks.utility.super-destroyer-guidance-uplink")){
  uplink_count++;assert(ml_equal(g_equip[k].kind,"utility"));
  assert(ml_equal(g_equip[k].category,"auxiliary"));
 }
 assert(uplink_count==1);

 assert(ml_equal(g_frames[0].id,"somethinglurks.frame.scout"));
 assert(ml_frame_paused("somethinglurks.frame.soldier"));
 assert(ml_equal(g_frames[1].id,"somethinglurks.frame.assault"));
 assert(ml_equal(g_frames[1].armor,"heavy")&&ml_equal(g_frames[1].speed,"slow"));
 for(int f=0;f<g_frame_count;f++){
  assert(g_frames[f].slots==7);
  assert(ml_equal(g_frames[f].slot[0].id,"weapon.left_arm"));
  assert(ml_equal(g_frames[f].slot[3].id,"passive.2"));
  assert(ml_equal(g_frames[f].slot[4].position,"Support Utility"));
  assert(ml_equal(g_frames[f].slot[5].id,"utility.2"));
  assert(ml_equal(g_frames[f].slot[5].position,"Auxiliary Utility"));
  assert(ml_equal(g_frames[f].slot[6].id,"reactor.1"));
 }
 printf("EXOLab catalog OK: %d built-in frames, %d equipment items.\n",g_frame_count,g_equip_count);
 return 0;
}
