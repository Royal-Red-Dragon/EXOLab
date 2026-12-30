/* Rigid frame details and pilot-controlled headlamps. */
#ifndef EXOLAB_FRAME_VISUALS_H
#define EXOLAB_FRAME_VISUALS_H

extern int exolab_rig_socket_pose(HfMod*,uint32_t,uint32_t,float[16]);
extern uint32_t exolab_rig_attach(HfMod*,uint32_t,uint32_t,uint64_t);
extern int exolab_rig_live(HfMod*,uint32_t,uint64_t);
extern void exolab_rig_detach(HfMod*,uint32_t,uint64_t);

static const struct {uint32_t socket;const char *resource;} frame_visual_parts[]=FRAME_VISUAL_PARTS;
enum { FRAME_VISUAL_COUNT=sizeof frame_visual_parts/sizeof *frame_visual_parts };
static struct FrameVisual {
    uint32_t unit,child[FRAME_VISUAL_COUNT];
    float settle,pilot_settle;
} frame_visuals[NR_MAX];
static uint64_t frame_visual_package,frame_visual_models[FRAME_VISUAL_COUNT];
static float frame_visual_poll;

static void frame_visual_remove(HfMod *mod,struct FrameVisual *visual,unsigned part) {
    if(visual->child[part])
        exolab_rig_detach(mod,visual->child[part],frame_visual_models[part]);
    visual->child[part]=0;
}

static void frame_visual_end(HfMod *mod,const HfStateEvent *event,void *user) {
    (void)event;(void)user;
    for(unsigned i=0;i<NR_MAX;i++){
        for(unsigned part=0;part<FRAME_VISUAL_COUNT;part++)
            frame_visual_remove(mod,&frame_visuals[i],part);
        frame_visuals[i]=(struct FrameVisual){0};
    }
    frame_visual_poll=0.f;
}

static void frame_visual_tick(HfMod *mod,float dt,void *user) {
    (void)user;
    const HfApi *api=HF_API(mod);
    if(api->game_state(mod)!=HF_STATE_MISSION || !nr_count || dt<=0.f || dt>.5f)return;
    if(!frame_visual_package){
        frame_visual_package=api->resource_hash(FRAME_VISUAL_ROOT);
        for(unsigned i=0;i<FRAME_VISUAL_COUNT;i++)
            frame_visual_models[i]=api->resource_hash(frame_visual_parts[i].resource);
    }

    uint32_t pilot=nm_current>=0 && nm_heartbeat_age<.30f?ss_unit:0;
    /* Extinguish on the first tick after dismount. Spawning and recovery can
       use a slower poll while the frame and its package finish loading. */
    for(unsigned i=0;i<nr_count;i++){
        struct FrameVisual *visual=&frame_visuals[i];
        if(visual->unit && visual->unit!=pilot){
            visual->pilot_settle=0.f;
            for(unsigned part=FRAME_VISUAL_TRIM_COUNT;part<FRAME_VISUAL_COUNT;part++)
                frame_visual_remove(mod,visual,part);
        }
    }
    frame_visual_poll+=dt;
    if(frame_visual_poll<.25f)return;
    frame_visual_poll=0.f;
    if(api->load_package(mod,frame_visual_package)!=HF_PACKAGE_RESIDENT)return;
    for(unsigned i=0;i<nr_count;i++){
        struct FrameVisual *visual=&frame_visuals[i];
        uint32_t unit=0;
        scout_entity_unit(mod,nr_scouts[i].entity,&unit);
        if(unit && !exolab_rig_live(mod,unit,FRAME_VISUAL_UNIT))unit=0;
        if(unit!=visual->unit){
            for(unsigned part=0;part<FRAME_VISUAL_COUNT;part++)
                frame_visual_remove(mod,visual,part);
            *visual=(struct FrameVisual){.unit=unit};
        }
        if(!unit)continue;
        if(visual->settle<.75f){visual->settle+=.25f;continue;}
        if(unit==pilot && visual->pilot_settle<.75f)visual->pilot_settle+=.25f;
        unsigned limit=unit==pilot && visual->pilot_settle>=.75f?FRAME_VISUAL_COUNT:FRAME_VISUAL_TRIM_COUNT;
        for(unsigned part=0;part<limit;part++){
            uint64_t model=frame_visual_models[part];
            if(!exolab_rig_live(mod,visual->child[part],model)){
                visual->child[part]=exolab_rig_attach(mod,unit,frame_visual_parts[part].socket,model);
                if(visual->child[part])break;
            }
        }
    }
}
#endif

