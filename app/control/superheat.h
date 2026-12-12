#ifndef ARCTON_SUPERHEAT_H
#define ARCTON_SUPERHEAT_H
#include "app_types.h"
typedef struct { float kp, ki, kd, deadband_k, integral_min, integral_max, max_delta_steps; } sh_tuning_t;
typedef struct {
    sh_tuning_t tuning;
    float integral,previous_error,quiet_s;
    bool initialized,adaptive;
    uint8_t reversals;
} superheat_controller_t;
arcton_status_t superheat_calculate(float suction_temp_c, float saturation_temp_c, float *superheat_k);
void superheat_controller_init(superheat_controller_t *c, const sh_tuning_t *tuning);
int32_t superheat_controller_update(superheat_controller_t *c, float actual_k, float target_k, float dt_s);
#endif
