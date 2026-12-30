#ifndef EXOLAB_LIVE_ENTITY_H
#define EXOLAB_LIVE_ENTITY_H

/* Use the SDK descriptor lookup so HellForge can relocate its entity table. */
static inline int exolab_lookup_entity_unit(HfMod *mod, uint32_t entity, uint64_t expected, uint32_t *unit) {
    HfFn_EntityDescriptor describe=hf_fn_EntityDescriptor(mod);
    HfFn_UnitFromHandle resolve=hf_fn_UnitFromHandle(mod);
    if(!entity || entity==UINT32_MAX || !describe || !resolve)return 0;
    const uint8_t *address=describe(entity);
    struct { uint64_t resource; uint32_t entity, handle; } descriptor;
    if(!address || HF_API(mod)->read((uintptr_t)address,&descriptor,sizeof descriptor) ||
       descriptor.entity!=entity || descriptor.resource!=expected ||
       !descriptor.handle || !resolve(descriptor.handle))return 0;
    *unit=descriptor.handle;
    return 1;
}

#endif
