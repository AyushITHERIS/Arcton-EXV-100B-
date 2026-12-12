#ifndef ARCTON_EXV_MOTION_H
#define ARCTON_EXV_MOTION_H
#include "app_types.h"
#include "profiles.h"
typedef enum { EXV_UNREFERENCED, EXV_HOMING, EXV_READY, EXV_MOVING, EXV_FAULT } exv_state_t;
typedef struct { const valve_profile_t *profile; exv_state_t state;
    int32_t position_steps, target_steps;
    uint32_t started_ms, timeout_ms; bool referenced; } exv_motion_t;
void exv_motion_init(exv_motion_t *m,const valve_profile_t *profile);
arcton_status_t exv_motion_home(exv_motion_t *m);
arcton_status_t exv_motion_move_to(exv_motion_t *m,int32_t target_steps);
void exv_motion_update(exv_motion_t *m);
void exv_motion_abort(exv_motion_t *m);
/* Application-qualified stop position; may lie below the operating minimum.
 * Never use this API for ordinary control or an unreferenced valve. */
arcton_status_t exv_motion_move_safe(exv_motion_t *m,int32_t target_steps);
#endif
