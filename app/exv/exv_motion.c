#include "exv_motion.h"
#include "bsp_api.h"
#include <stddef.h>
#include <string.h>

void exv_motion_init(exv_motion_t *m, const valve_profile_t *p)
{
    if (m == NULL) { return; }
    memset(m, 0, sizeof(*m));
    m->profile = p;
    m->state = EXV_UNREFERENCED;
    bsp_exv_abort();
    bsp_exv_set_enable(false);
}

void exv_motion_abort(exv_motion_t *m)
{
    if (m == NULL) { return; }
    bsp_exv_abort();
    bsp_exv_set_enable(false);
    m->referenced = false;
    m->state = EXV_FAULT;
}

static arcton_status_t start(exv_motion_t *m, bool direction, uint32_t pulses,
                             uint32_t rate, exv_state_t state)
{
    if (rate == 0U || pulses == 0U) { return ARCTON_E_RANGE; }
    bsp_exv_set_direction(direction);
    bsp_exv_set_enable(true);
    if (!bsp_exv_step_start(pulses, rate)) {
        exv_motion_abort(m);
        return ARCTON_E_IO;
    }
    m->started_ms = bsp_time_ms();
    m->timeout_ms = (pulses * 1000U + rate - 1U) / rate + 2000U;
    m->state = state;
    return ARCTON_OK;
}

arcton_status_t exv_motion_home(exv_motion_t *m)
{
    uint32_t rate;
    if (m == NULL || !valve_profile_is_valid(m->profile) || bsp_exv_is_busy()) {
        return ARCTON_E_STATE;
    }
    m->referenced = false;
    m->target_steps = 0; /* Mechanical closed reference, not operating minimum. */
    rate = m->profile->max_step_rate_hz / 4U;
    if (rate == 0U) { rate = 1U; }
    return start(m, !m->profile->opening_is_positive, m->profile->home_max_steps,
                 rate, EXV_HOMING);
}

static arcton_status_t move(exv_motion_t *m, int32_t target, bool safe)
{
    int32_t delta;
    if (m == NULL || !valve_profile_is_valid(m->profile) || !m->referenced ||
        m->state != EXV_READY || bsp_exv_is_busy()) { return ARCTON_E_STATE; }
    if (target < (safe ? 0 : m->profile->min_steps) ||
        target > (safe ? m->profile->total_steps : m->profile->max_steps)) {
        return ARCTON_E_RANGE;
    }
    delta = target - m->position_steps;
    if (delta == 0) { return ARCTON_OK; }
    m->target_steps = target;
    return start(m, (delta > 0) == m->profile->opening_is_positive,
                 (uint32_t)(delta > 0 ? delta : -delta),
                 m->profile->max_step_rate_hz, EXV_MOVING);
}

arcton_status_t exv_motion_move_to(exv_motion_t *m,int32_t target)
{
    return move(m,target,false);
}
arcton_status_t exv_motion_move_safe(exv_motion_t *m,int32_t target)
{
    return move(m,target,true);
}

void exv_motion_update(exv_motion_t *m)
{
    if (m == NULL || (m->state != EXV_MOVING && m->state != EXV_HOMING)) { return; }
    if (!bsp_exv_is_busy()) {
        if (!bsp_exv_completed_successfully()) { exv_motion_abort(m); return; }
        m->position_steps = m->target_steps;
        m->referenced = true;
        m->state = EXV_READY;
    } else if ((uint32_t)(bsp_time_ms() - m->started_ms) >= m->timeout_ms) {
        exv_motion_abort(m);
    }
}
