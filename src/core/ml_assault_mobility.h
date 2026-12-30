#ifndef ML_ASSAULT_MOBILITY_H
#define ML_ASSAULT_MOBILITY_H

/* Patriot travels at 5 m/s with a divisor of 4 on the stock clips. */
/* The exported Assault state machine still initializes its private variable
 * to the divisor for the original 2 m/s walk. */
#define ML_ASSAULT_ASSET_WALK_DIVISOR 10.f
#define ML_ASSAULT_WALK_SPEED_MPS 3.0f
#define ML_ASSAULT_SPRINT_SPEED_MPS 6.0f
#define ML_ASSAULT_WALK_DIVISOR (4.0f * 5.0f / ML_ASSAULT_WALK_SPEED_MPS)
#define ML_ASSAULT_SPRINT_DIVISOR (4.0f * 5.0f / ML_ASSAULT_SPRINT_SPEED_MPS)

#endif
