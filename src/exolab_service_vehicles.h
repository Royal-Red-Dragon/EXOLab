#ifndef EXOLAB_SERVICE_VEHICLES_H
#define EXOLAB_SERVICE_VEHICLES_H

static uint64_t gunner_frv, presidential_exo;

static uint64_t vehicle_payload(HfMod *mod, uint32_t type)
{
    const HfApi *api=HF_API(mod);
    HfStratagemSettings row;
    const uintptr_t ptr=api->stratagem_row(type);
    if(!ptr || api->read(ptr,&row,sizeof row) || row.type!=type ||
       !row.payload || !row.payload_count || row.payload_count>8)
        return 0;
    uint64_t payload[8];
    if(api->read((uintptr_t)row.payload,payload,row.payload_count*sizeof *payload))
        return 0;
    for(unsigned i=0;i<row.payload_count;i++)
        if(payload[i] && hf_record(mod,payload[i],HfVehicleMotion))
            return payload[i];
    return 0;
}

static void service_resolve_vehicles(HfMod *mod)
{
    if(!gunner_frv)gunner_frv=vehicle_payload(mod,HF_STRATAGEM_M102_GUNNER_FRV);
    if(!presidential_exo)presidential_exo=vehicle_payload(mod,HF_STRATAGEM_DROPOFF_COMBAT_WALKER_PRESIDENT_REWARD);
}

static int supported_vehicle(uint64_t id)
{
    if(!id)return 0;
    if(id==gunner_frv || id==presidential_exo || exolab_chassis_frame(id))
        return 1;
    switch(id){
        case HF_ENTITY_EXO45_PATRIOT_EXOSUIT:
        case HF_ENTITY_EXO49_EMANCIPATOR_EXOSUIT:
        case HF_ENTITY_EXO51_LUMBERER_EXOSUIT:
        case HF_ENTITY_EXO55_BREAKTHROUGH_EXOSUIT:
        case HF_ENTITY_M103_SUPPLY_FRV:
        case HF_ENTITY_M104_INCINERATOR_FRV:
        case HF_ENTITY_TD110_MAELSTROM:
        case HF_ENTITY_TD220_BASTION_MK_XVI:
            return 1;
        default:
            return 0;
    }
}

static int service_supported_resource(HfMod *mod,uint64_t id)
{
    if(supported_vehicle(id))return 1;
    /* Mission-spawned Gunner FRVs can be present without a usable stratagem
     * payload. Recognize the stock FRV gun on a drivable chassis record. */
    if(gunner_frv || !id)return 0;
    const HfMount *mount=hf_record(mod,id,HfMount);
    const uint64_t stock_hmg=UINT64_C(0x085c1edb038ec24e);
    if(!mount || (mount->slot0_entity!=stock_hmg && mount->slot1_entity!=stock_hmg &&
       mount->slot2_entity!=stock_hmg && mount->slot3_entity!=stock_hmg &&
       mount->slot4_entity!=stock_hmg) || !hf_record(mod,id,HfVehicleMotion))return 0;
    gunner_frv=id;
    HF_API(mod)->log(mod,"EXOLAB VEHICLE SERVICE: Gunner FRV resolved from chassis mounts: %016llx",
                    (unsigned long long)id);
    return 1;
}

#endif
