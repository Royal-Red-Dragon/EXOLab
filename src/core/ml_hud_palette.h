#ifndef MECHLAB_HUD_PALETTE_H
#define MECHLAB_HUD_PALETTE_H
#include "ml_api.h"
#include "sdk/hellforge_overlay.h"
/* Shared HUD renderer's actual heat color, also exercised by regression tests.
   Red has priority over the normal >50% orange threshold. The reactor's
   overheat latch is cleared only once temperature drops below 50%. */
static inline HfColour ml_heat_colour(uint32_t permille,uint32_t flags){
 if(flags&ML_FLAG_OVERHEAT) return HF_RGBA(248,59,49,245);
 if(permille>500u) return HF_RGBA(247,151,60,240);
 return HF_RGBA(236,242,247,240);
}
#endif
