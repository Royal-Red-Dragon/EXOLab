/* EXO-45S Scout v0.5.8 — read-only native motion telemetry.
 * Derived independently from HellForge's documented event callbacks and its
 * game-build-25480438 entity/pose data layout. This probes positions only:
 * it never writes a transform, physics velocity, or animation state.
 */
#ifndef SCOUT_MOTION_PROBE_H
#define SCOUT_MOTION_PROBE_H
#include <stdint.h>
#include "../live_entity.h"

static uint32_t scout_probe_entity;
static float scout_probe_age, scout_probe_elapsed;
static float scout_probe_prior[3];
static uint32_t scout_probe_valid, scout_probe_samples, scout_probe_fails;
static float scout_probe_min, scout_probe_max, scout_probe_sum;

static int scout_read(HfMod *mod, uintptr_t ptr, void *dst, unsigned size) {
    return ptr >= 0x10000u && !HF_API(mod)->read(ptr, dst, size);
}
static int scout_ptr(HfMod *mod, uintptr_t addr, uintptr_t *out) {
    return scout_read(mod, addr, out, 8) && *out >= 0x10000u && (*out >> 47)==0;
}

int exolab_entity_unit(HfMod *mod, uint32_t entity, uint64_t expected, uint32_t *unit) {
    return exolab_lookup_entity_unit(mod,entity,expected,unit);
}

static int scout_entity_unit(HfMod *mod, uint32_t entity, uint32_t *unit) {
    for(unsigned slot=0;slot<EXOLAB_SQUAD_SIZE;slot++)
        if(exolab_lookup_entity_unit(mod,entity,frame_chassis[slot],unit))return 1;
    return 0;
}

/* The root node matrix's translation (offset +0x30). Known guarded vtables
 * are checked before reading the native pose. Failure disables samples. */
static int scout_root_xyz(HfMod *mod, uint32_t unit, float xyz[3]) {
    const HfApi *api=HF_API(mod);size_t n=0;
    uintptr_t exe=api->module_base("helldivers2.exe",&n),registry;
    if(!exe||n<=0x1a100f8u||!scout_ptr(mod,exe+0x1a100f0u,&registry))return 0;
    uint32_t count=0,idx=unit&0x3fffffu,named=0;uint8_t generation=0;
    uintptr_t generations,objects,obj,vtable,method,pose,graph;
    if(!scout_read(mod,registry+0x98u,&count,4)||idx>=count||
       !scout_ptr(mod,registry+0xa0u,&generations)||
       !scout_read(mod,generations+idx,&generation,1)||
       generation!=(uint8_t)((unit>>22)&0xffu)||
       !scout_ptr(mod,registry+0x88u,&objects)||
       !scout_ptr(mod,objects+(uintptr_t)idx*8,&obj)||
       !scout_read(mod,obj+8,&named,4)||named!=unit||
       !scout_ptr(mod,obj,&vtable)||!scout_ptr(mod,vtable+0xe8u,&method))return 0;
    uint8_t insn[5];
    if(!scout_read(mod,method,insn,5))return 0;
    const uint8_t a[5]={0x48,0x8d,0x41,0x48,0xc3};
    const uint8_t b[5]={0x48,0x8d,0x41,0x60,0xc3};
    int same_a=1,same_b=1;
    for(int i=0;i<5;i++){if(insn[i]!=a[i])same_a=0;if(insn[i]!=b[i])same_b=0;}
    if(vtable==exe+0x16770e0u && method==exe+0x2cac50u && same_a)graph=obj+0x48u;
    else if(method==exe+0x2bd870u && same_b)graph=obj+0x60u;
    else return 0;
    if(!scout_ptr(mod,graph+0x28u,&pose)||!scout_read(mod,pose+0x30u,xyz,12))return 0;
    for(int k=0;k<3;k++)if(!(xyz[k]==xyz[k])||xyz[k]>100000.f||xyz[k]<-100000.f)return 0;
    return 1;
}

static void scout_spawned(HfMod *mod,const HfSpawnEvent *ev,void *unused) {
    (void)unused;
    if(!ev||!frame_matches_chassis(ev->resource)||!ev->authority)return;
    scout_probe_entity=ev->entity;
    scout_probe_age=0;scout_probe_elapsed=0;scout_probe_valid=0;
    scout_probe_samples=scout_probe_fails=0;
    scout_probe_min=1e9f;scout_probe_max=0;scout_probe_sum=0;
    HF_API(mod)->log(mod,"EXOLAB SCOUT 0.5.8 MOBILITY: tracking local spawned chassis entity=%u (measurement starts after Pelican delivery)",ev->entity);
}

static void scout_probe_tick(HfMod *mod,float dt,void *unused) {
    (void)unused;
    if(!scout_probe_entity||dt<=0||dt>1.f)return;
    scout_probe_age+=dt;scout_probe_elapsed+=dt;
    if(scout_probe_age>180.f){scout_probe_entity=0;return;}
    if(scout_probe_age<10.f || scout_probe_elapsed<0.20f)return;
    float elapsed=scout_probe_elapsed;scout_probe_elapsed=0;
    uint32_t unit=0;float pos[3];
    if(!scout_entity_unit(mod,scout_probe_entity,&unit)||!scout_root_xyz(mod,unit,pos)){
        scout_probe_valid=0;
        if(++scout_probe_fails==25)HF_API(mod)->log(mod,"EXOLAB SCOUT 0.5.8 MOBILITY: pose read unavailable; native reader disabled until a valid pose is available");
        return;
    }
    scout_probe_fails=0;
    if(scout_probe_valid){
        float x=pos[0]-scout_probe_prior[0],y=pos[1]-scout_probe_prior[1];
        float speed=__builtin_sqrtf(x*x+y*y)/elapsed;
        if(speed<100.f){
            if(speed<scout_probe_min)scout_probe_min=speed;
            if(speed>scout_probe_max)scout_probe_max=speed;
            scout_probe_sum+=speed;scout_probe_samples++;
            if(scout_probe_samples>=20){
                HF_API(mod)->log(mod,"EXOLAB SCOUT 0.5.8 MOBILITY: entity=%u avg=%.3f m/s min=%.3f max=%.3f samples=%u age=%.1f s (walk, stop, turn, and Shift-test separately)",
                   scout_probe_entity,(double)(scout_probe_sum/scout_probe_samples),(double)scout_probe_min,(double)scout_probe_max,scout_probe_samples,(double)scout_probe_age);
                scout_probe_samples=0;scout_probe_min=1e9f;scout_probe_max=0;scout_probe_sum=0;
            }
        }
    }
    for(int k=0;k<3;k++)scout_probe_prior[k]=pos[k];scout_probe_valid=1;
}
#endif

