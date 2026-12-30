#ifndef ML_ASSAULT_CHIN_H
#define ML_ASSAULT_CHIN_H

#define ML_CHIN_CAPACITY 2000u

/* Game-thread snapshot: 0 hides the row, -1 shows unavailable telemetry,
   positive values encode rounds + 1 so an empty magazine stays visible. */
int32_t exolab_assault_chin_ammo(HfMod *mod,uint32_t chassis,uint32_t unit);

enum { ML_CHIN_CLEAR=1, ML_CHIN_HIT=2, ML_CHIN_NEAR_HIT=3 };

/* Publish the screen-height coordinates, HUD radius and state atomically.
   X spans [-4,4], Y spans [0,1], and radius uses quarter HUD units. */
static inline uint64_t ml_chin_pack_reticle(float x,float y,float radius,unsigned state) {
    uint64_t qx=(uint32_t)((x+4.f)*8191.875f+.5f);
    uint64_t qy=(uint32_t)(y*65535.f+.5f);
    uint64_t qr=(uint32_t)(radius*4.f+.5f);
    return qx|(qy<<16)|(qr<<32)|((uint64_t)state<<40);
}
static inline unsigned ml_chin_unpack_reticle(uint64_t data,float *x,float *y,float *radius) {
    *x=(float)(data&65535u)/8191.875f-4.f;
    *y=(float)((data>>16)&65535u)/65535.f;
    *radius=(float)((data>>32)&255u)*.25f;
    return (unsigned)(data>>40);
}
uint64_t exolab_assault_chin_reticle(void);

#endif
