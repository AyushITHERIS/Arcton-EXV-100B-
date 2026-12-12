#ifndef ARCTON_STATE_MACHINE_H
#define ARCTON_STATE_MACHINE_H
#include "app_types.h"
typedef enum { ST_POWER_UP, ST_SELF_TEST, ST_COMMISSIONING_REQUIRED, ST_SENSOR_VALIDATION, ST_DRIVER_INIT, ST_HOMING, ST_STANDBY, ST_WAIT_ENABLE, ST_STARTUP_CONTROL, ST_NORMAL_CONTROL, ST_PROTECTION_ACTIVE, ST_FAULT, ST_SERVICE_MANUAL, ST_EMERGENCY } controller_state_t;
typedef struct { controller_state_t state; uint32_t entered_ms; } controller_sm_t;
void controller_sm_init(controller_sm_t *sm,uint32_t now_ms);
void controller_sm_transition(controller_sm_t *sm,controller_state_t next,uint32_t now_ms);
#endif
