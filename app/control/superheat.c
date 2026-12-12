#include "superheat.h"
#include <math.h>
#include <string.h>

static float clamp(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

arcton_status_t superheat_calculate(float suction, float saturation, float *sh)
{
    if (sh == NULL || !isfinite(suction) || !isfinite(saturation)) {
        return ARCTON_E_INVALID;
    }
    *sh = suction - saturation;
    return isfinite(*sh) ? ARCTON_OK : ARCTON_E_RANGE;
}

void superheat_controller_init(superheat_controller_t *c, const sh_tuning_t *t)
{
    if (c != NULL) {
        memset(c, 0, sizeof(*c));
        if (t != NULL) { c->tuning = *t; }
    }
}

int32_t superheat_controller_update(superheat_controller_t *c, float actual,
                                    float target, float dt)
{
    float e, derivative, candidate, out;
    if (c == NULL || !isfinite(actual) || !isfinite(target) ||
        !isfinite(dt) || dt <= 0.0F || dt > 2.0F) { return 0; }
    if (!isfinite(c->tuning.kp) || !isfinite(c->tuning.ki) ||
        !isfinite(c->tuning.kd) || !isfinite(c->tuning.deadband_k) ||
        !isfinite(c->tuning.integral_min) || !isfinite(c->tuning.integral_max) ||
        !isfinite(c->tuning.max_delta_steps) || c->tuning.kp < 0.0F ||
        c->tuning.ki < 0.0F || c->tuning.kd < 0.0F ||
        c->tuning.deadband_k < 0.0F || c->tuning.integral_min > c->tuning.integral_max ||
        c->tuning.max_delta_steps < 0.0F || c->tuning.max_delta_steps > 65535.0F) {
        return 0;
    }
    /* Positive output opens the valve: excessive SH requires more refrigerant. */
    e = actual - target;
    if(!isfinite(e)) { return 0; }
    if (fabsf(e) <= c->tuning.deadband_k) { e = 0.0F; }
    if(c->adaptive) {
        if(e*c->previous_error<0.0F) {
            if(c->reversals<4U) { ++c->reversals; }
            c->quiet_s=0;
            c->integral=0;
        } else if((c->quiet_s+=dt)>=5.0F) {
            c->quiet_s=0;
            if(c->reversals) { --c->reversals; }
        }
        if(e==0) { c->integral=0; c->initialized=false; return 0; }
    }
    derivative = c->initialized ? (e - c->previous_error) / dt : 0.0F;
    candidate = clamp(c->integral + e * dt,
                      c->tuning.integral_min, c->tuning.integral_max);
    out = c->tuning.kp * e + c->tuning.ki * candidate + c->tuning.kd * derivative;
    if (!((out > c->tuning.max_delta_steps && e > 0.0F) ||
          (out < -c->tuning.max_delta_steps && e < 0.0F))) {
        c->integral = candidate;
    }
    out = c->tuning.kp * e + c->tuning.ki * c->integral + c->tuning.kd * derivative;
    c->previous_error = e;
    c->initialized = true;
    if (!isfinite(out)) { return 0; }
    if(c->adaptive && c->reversals>=2U) { out*=1.0F-0.125F*c->reversals; }
    return (int32_t)clamp(out, -c->tuning.max_delta_steps, c->tuning.max_delta_steps);
}
