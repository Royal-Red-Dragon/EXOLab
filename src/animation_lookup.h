#ifndef EXOLAB_ANIMATION_LOOKUP_H
#define EXOLAB_ANIMATION_LOOKUP_H

/* Some SDK 20 loaders fail the named lookups. Try the SDK's original-code
 * matcher against the shipped 25480438 signatures before using either address.
 * A mismatch leaves all animation writes disabled. */
static void exolab_animation_functions(HfMod *mod,HfFn_UnitAnimationGetVariable *get,
                                       HfFn_UnitAnimationSetVariable *set) {
    *get=hf_fn_UnitAnimationGetVariable(mod);
    *set=hf_fn_UnitAnimationSetVariable(mod);
    if(*get && *set)return;
    const HfApi *api=HF_API(mod);
    size_t size=0;
    uintptr_t exe=api->module_base("helldivers2.exe",&size);
    if(!exe || size!=60719104u || !api->code_matches)return;
    uintptr_t get_address=exe+0x201D50u, set_address=exe+0x201DF0u;
    if(!*get && api->code_matches(get_address,
       "48 89 5C 24 08 57 48 83 EC 20 8B FA E8 5F BB E9 FF 48 8B C8 48 8B D8 4C 8B 00 41 FF 90 B0 01 00 00"))
        *get=(HfFn_UnitAnimationGetVariable)get_address;
    if(!*set && api->code_matches(set_address,
       "48 89 5C 24 08 57 48 83 EC 30 0F 29 74 24 20 0F 28 F2 8B FA E8 B7 BA E9 FF 48 8B C8 48 8B D8 4C 8B 00"))
        *set=(HfFn_UnitAnimationSetVariable)set_address;
}

/* exolab_walk_divisor, appended to the three private chassis graphs. */
#define EXOLAB_GAIT_VARIABLE UINT32_C(0x17282815)
#define EXOLAB_GAIT_INDEX 7
#include "frames/sprint_ramp.h"
static HfFn_UnitAnimationFindVariable exolab_animation_find(HfMod *mod) {
    HfFn_UnitAnimationFindVariable find=hf_fn_UnitAnimationFindVariable(mod);
    if(find)return find;
    const HfApi *api=HF_API(mod);
    size_t size=0;
    uintptr_t exe=api->module_base("helldivers2.exe",&size);
    if(!exe || size!=60719104u || !api->code_matches)return NULL;
    uintptr_t address=exe+0x201C20u;
    if(!api->code_matches(address,
       "48 89 5C 24 08 57 48 83 EC 20 8B DA E8 8F BC E9 FF 48 8B C8 48 8B F8 4C 8B 00 41 FF 90 B0 01 00 00"))
        return NULL;
    return (HfFn_UnitAnimationFindVariable)address;
}

#endif
