#include "core/sdk/hellforge_mod.h"
/* One HellForge entry point, independent source modules and callback registries.
 * Must register the framework first; each module registers unique chassis
 * resource IDs and its own verified update callbacks. */
int exolab_core_init(const HfApi*,HfMod*);
int exolab_scout_init(const HfApi*,HfMod*);
int exolab_assault_init(const HfApi*,HfMod*);
int exolab_deploy_init(const HfApi*,HfMod*);
int exolab_rrp_init(const HfApi*,HfMod*);
int exolab_ballista_init(const HfApi*,HfMod*);
int exolab_drumbeat_init(const HfApi*,HfMod*);
int exolab_mender_init(const HfApi*,HfMod*);
int exolab_resupply_pod_init(const HfApi*,HfMod*);
int exolab_terminal_init(const HfApi*,HfMod*);
HF_MOD_EXPORT int hellforge_mod_init(const HfApi*api,HfMod*mod){
 if(!api||!mod||api->version<20)return 1;
 static const struct {
  const char *name;
  int (*init)(const HfApi*,HfMod*);
 } modules[]={
  {"core",exolab_core_init},{"Scout",exolab_scout_init},
  {"Assault",exolab_assault_init},{"deployment",exolab_deploy_init},{"repair and rearm",exolab_rrp_init},
  {"Ballista",exolab_ballista_init},{"Drumbeat",exolab_drumbeat_init}
 };
 for(unsigned i=0;i<sizeof modules/sizeof modules[0];i++){
  int status=modules[i].init(api,mod);
  if(status){
   api->log(mod,"EXOLAB STARTUP: %s initialization failed (%d)",modules[i].name,status);
   return status;
  }
 }
 if(exolab_mender_init(api,mod))api->log(mod,"EXOLAB MENDER: initialization failed");
 if(exolab_resupply_pod_init(api,mod))api->log(mod,"EXOLAB RESUPPLY POD: initialization failed");
 if(exolab_terminal_init(api,mod))api->log(mod,"EXOLAB TERMINAL: initialization failed");
 api->log(mod,"EXOLAB 0.14.250 initialized: four Scout and two Assault chassis in the shared pool");
 return 0;
}
/* CRT-free scalar sqrt for verified movement measurements. */
float sqrtf(float x){float r;__asm__ __volatile__("sqrtss %1, %0":"=x"(r):"x"(x));return r;}










