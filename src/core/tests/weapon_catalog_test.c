/* Offline smoke test of v0.5.0 stock-preserving weapons catalog. */


#include "../sdk/hellforge_mod.h"
#undef NDEBUG
#include <assert.h>
#ifdef NDEBUG
#error assertions required
#endif
#include <stdio.h>
static int g_active_profile=-1;
#include "../ml_catalog.h"
int main(int argc,char**argv){
 assert(argc==2);
 FILE*f=fopen(argv[1],"rb");assert(f);
 size_t n=fread(g_read_buffer,1,sizeof g_read_buffer-1,f);fclose(f);
 assert(n>0);g_read_buffer[n]=0;
 assert(ml_catalog_read(g_read_buffer,(int)n,"mech-lab.core"));
 assert(g_equip_count==121);
 int carronades=0;
 for(int i=0;i<g_equip_count;i++){
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.hsg121-left")){assert(g_equip[i].mount_mask==1);carronades++;}
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.hsg121-right")){assert(g_equip[i].mount_mask==2);carronades++;}
 }
 assert(carronades==2);
 int left=0,right=0,cooling=0,base_l=0,base_r=0,compat_l=0,compat_r=0,flamer=0,cannon=0,shield=0,flak=0;
 for(int i=0;i<g_equip_count;i++){
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.emancipator-autocannon-left")){
   assert(g_equip[i].mount_mask==1u);left++;
  }
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.emancipator-autocannon-right")){
   assert(g_equip[i].mount_mask==2u);right++;
  }
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.patriot-rocket-left")){
   assert(g_equip[i].mount_mask==1u);base_l++;
  }
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.patriot-gatling-right")){
   assert(g_equip[i].mount_mask==2u);base_r++;
  }
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.compatriot-gatling-left")){
   assert(g_equip[i].mount_mask==1u);compat_l++;
  }
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.compatriot-gatling-right")){
   assert(g_equip[i].mount_mask==2u);compat_r++;
  }
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.lumberer-flamethrower-left")){assert(g_equip[i].mount_mask==1u);flamer++;}
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.lumberer-cannon-right")){assert(g_equip[i].mount_mask==2u);cannon++;}
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.breakthrough-shield-left")){assert(g_equip[i].mount_mask==1u);shield++;}
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.breakthrough-flak-right")){assert(g_equip[i].mount_mask==2u);flak++;}
  if(ml_equal(g_equip[i].id,"somethinglurks.passive.internal-cooling-matrix"))cooling++;
 }
 assert(left==1&&right==1&&cooling==1&&base_l==1&&base_r==1&&compat_l==1&&compat_r==1&&flamer==1&&cannon==1&&shield==1&&flak==1);
 int ballista_l=0,ballista_r=0;
 for(int i=0;i<g_equip_count;i++){
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.spearhead-loft-left")){
   assert(g_equip[i].mount_mask==1u);ballista_l++;
  }
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.ballista-right")){
   assert(g_equip[i].mount_mask==2u);ballista_r++;
  }
 }
 assert(ballista_l==1&&ballista_r==1);

 int drumbeat_left=0,drumbeat_right=0;
 for(int i=0;i<g_equip_count;i++){
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.heavy-machine-gun-left"))
   drumbeat_left=g_equip[i].mount_mask==1u;
  if(ml_equal(g_equip[i].id,"somethinglurks.weapon.heavy-machine-gun-right"))
   drumbeat_right=g_equip[i].mount_mask==2u;
 }
 assert(drumbeat_left && drumbeat_right);
 const char *new_arms[]={
  "somethinglurks.weapon.suffrage-left","somethinglurks.weapon.suffrage-right",
  "somethinglurks.weapon.phased-plasma-repeater-left","somethinglurks.weapon.phased-plasma-repeater-right",
  "somethinglurks.weapon.guillotine-left","somethinglurks.weapon.guillotine-right",
  "somethinglurks.weapon.eagle-roar-left","somethinglurks.weapon.eagle-roar-right",
  "somethinglurks.weapon.gladius-left","somethinglurks.weapon.gladius-right",
  "somethinglurks.weapon.tesla-left","somethinglurks.weapon.tesla-right",
  "somethinglurks.weapon.chemical-left","somethinglurks.weapon.chemical-right",
  "somethinglurks.weapon.libertas-left","somethinglurks.weapon.libertas-right",
  "somethinglurks.weapon.howitzer-left","somethinglurks.weapon.howitzer-right",
  "somethinglurks.weapon.mgl33-left","somethinglurks.weapon.mgl33-right",
  "somethinglurks.weapon.micro-rockets-left","somethinglurks.weapon.micro-rockets-right"
 };
 for(unsigned arm=0;arm<sizeof new_arms/sizeof *new_arms;arm++){
  int matches=0;
  for(int i=0;i<g_equip_count;i++)if(ml_equal(g_equip[i].id,new_arms[arm])){
   assert(g_equip[i].mount_mask==(1u<<(arm%2)));
   assert(g_equip[i].designation[0]);
   matches++;
  }
  assert(matches==1);
 }
 puts("Complete catalog and side-specific arm entries passed.");
 return 0;
}



