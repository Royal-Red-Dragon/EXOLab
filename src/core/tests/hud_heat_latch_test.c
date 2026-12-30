#include "../ml_hud_palette.h"
#include <assert.h>
#include <stdio.h>

int main(void){
    const MlRuntimeApi *api=mechlab_get_api(ML_RUNTIME_ABI);
    assert(api);
    MlFrameSpec frame={0}; frame.size=sizeof(frame);
    frame.max_heat=100.f; frame.max_fuel=100.f;
    frame.cooling_per_sec=10.f; frame.cooling_delay=0.f;
    frame.fuel_regen_per_sec=0.f; frame.fuel_regen_delay=0.f;
    frame.sprint_speed_scale=1.f; frame.heat_restart_fraction=.5f;
    frame.features=ML_FEATURE_SPRINT;
    assert(ml_heat_colour(0,0)==HF_RGBA(236,242,247,240));
    assert(ml_heat_colour(500,0)==HF_RGBA(236,242,247,240));
    assert(ml_heat_colour(501,0)==HF_RGBA(247,151,60,240));
    assert(ml_heat_colour(999,0)==HF_RGBA(247,151,60,240));
    assert(ml_heat_colour(1000,ML_FLAG_OVERHEAT)==HF_RGBA(248,59,49,245));
    assert(api->bind(501,601,&frame));
    assert(api->generate_heat(501,601,100.f));
    MlSnapshot s={0};s.size=sizeof(s);
    assert(api->get_snapshot(501,601,&s));
    assert(s.flags&ML_FLAG_OVERHEAT);
    assert(api->adjust(501,601,-49.f,0.f));
    assert(api->get_snapshot(501,601,&s));
    assert(s.heat==51.f && (s.flags&ML_FLAG_OVERHEAT));
    assert(api->adjust(501,601,-1.f,0.f));
    assert(api->get_snapshot(501,601,&s));
    assert(s.heat==50.f && (s.flags&ML_FLAG_OVERHEAT));
    ml_runtime_tick(.1f); /* cool to 49 while latch engaged */
    assert(api->get_snapshot(501,601,&s));
    assert(s.heat<50.f && !(s.flags&ML_FLAG_OVERHEAT));
    assert(ml_heat_colour((unsigned int)(s.heat*10.f+.5f),s.flags)==HF_RGBA(236,242,247,240));
    puts("HUD heat latch tests passed.");
    return 0;
}
