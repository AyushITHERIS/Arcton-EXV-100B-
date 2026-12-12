#include "controller_sequence.h"
#include <stddef.h>
#include <string.h>

void controller_sequence_init(controller_sequence_t *s, uint32_t now)
{
    if(s==NULL) { return; }
    memset(s,0,sizeof(*s));
    controller_sm_init(&s->sm,now);
    s->startup_ms=5000U; s->validation_ms=1000U; s->recovery_ms=5000U;
    s->initialization_timeout_ms=10000U;
}

static void transition(controller_sequence_t *s,controller_state_t state,uint32_t now)
{
    if(s->sm.state!=state) {
        controller_sm_transition(&s->sm,state,now);
        s->healthy_timing=false;
    }
}

static bool stable(controller_sequence_t *s,bool healthy,uint32_t now,uint32_t delay)
{
    if(!healthy) { s->healthy_timing=false; return false; }
    if(!s->healthy_timing) { s->healthy_since_ms=now; s->healthy_timing=true; }
    return (uint32_t)(now-s->healthy_since_ms)>=delay;
}

void controller_sequence_update(controller_sequence_t *s,
                                const sequence_inputs_t *in,uint32_t now)
{
    bool running;
    if(s==NULL || in==NULL) { return; }
    s->request_home=false; s->request_driver_init=false;
    s->allow_auto=false; s->allow_manual=false;
    s->request_stop=false; s->request_backup=false;
    running=in->run_enable && in->compressor_running;

    if(in->emergency || !in->interlock_ok) {
        transition(s,ST_EMERGENCY,now);
        s->request_stop=true; s->request_backup=true;
        return;
    }
    if(in->fatal_fault || (in->homing_failed && s->sm.state!=ST_FAULT &&
                          s->sm.state!=ST_EMERGENCY)) {
        transition(s,ST_FAULT,now); s->request_stop=true; return;
    }
    switch(s->sm.state) {
    case ST_POWER_UP:
        transition(s,ST_SELF_TEST,now);
        break;
    case ST_SELF_TEST:
        if(in->self_test_ok) {
            transition(s,in->commissioned ? ST_SENSOR_VALIDATION :
                       ST_COMMISSIONING_REQUIRED,now);
        } else if((uint32_t)(now-s->sm.entered_ms)>=s->initialization_timeout_ms) {
            transition(s,ST_FAULT,now);
        }
        break;
    case ST_COMMISSIONING_REQUIRED:
        if(in->commissioned) { transition(s,ST_SELF_TEST,now); }
        break;
    case ST_SENSOR_VALIDATION:
        if(!in->commissioned) { transition(s,ST_COMMISSIONING_REQUIRED,now); break; }
        if(stable(s,in->sensors_valid,now,s->validation_ms)) {
            transition(s,ST_DRIVER_INIT,now);
        } else if((uint32_t)(now-s->sm.entered_ms)>=s->initialization_timeout_ms) {
            transition(s,ST_FAULT,now);
        }
        break;
    case ST_DRIVER_INIT:
        if(!in->commissioned) { transition(s,ST_COMMISSIONING_REQUIRED,now); break; }
        if(!in->sensors_valid) { transition(s,ST_SENSOR_VALIDATION,now); break; }
        s->request_driver_init=true;
        if(in->driver_ready) {
            transition(s,ST_HOMING,now); s->request_home=true;
        } else if((uint32_t)(now-s->sm.entered_ms)>=s->initialization_timeout_ms) {
            transition(s,ST_FAULT,now);
        }
        break;
    case ST_HOMING:
        /* Motion engine owns homing timeout and completion verification. */
        if(!in->commissioned || !in->sensors_valid || !in->driver_ready) {
            transition(s,ST_FAULT,now); s->request_stop=true;
        } else if(in->valve_referenced) { transition(s,ST_STANDBY,now); }
        break;
    case ST_STANDBY:
        transition(s,ST_WAIT_ENABLE,now);
        break;
    case ST_WAIT_ENABLE:
        if(!in->commissioned) { transition(s,ST_COMMISSIONING_REQUIRED,now); }
        else if(!in->valve_referenced) { transition(s,ST_SENSOR_VALIDATION,now); }
        else if(in->manual_requested && in->manual_authorized) {
            transition(s,ST_SERVICE_MANUAL,now);
        } else if(running && in->sensors_valid && in->driver_ready &&
                  !in->protection_active) { transition(s,ST_STARTUP_CONTROL,now); }
        break;
    case ST_STARTUP_CONTROL:
    case ST_NORMAL_CONTROL:
        if(!in->commissioned) {
            transition(s,ST_COMMISSIONING_REQUIRED,now); s->request_stop=true;
        } else if(!in->sensors_valid || !in->driver_ready || !in->valve_referenced) {
            transition(s,ST_FAULT,now); s->request_stop=true;
        } else if(in->protection_active) {
            transition(s,ST_PROTECTION_ACTIVE,now); s->request_stop=true;
        } else if(!running) {
            transition(s,ST_STANDBY,now); s->request_stop=true;
        } else {
            s->allow_auto=true;
            if(s->sm.state==ST_STARTUP_CONTROL &&
               (uint32_t)(now-s->sm.entered_ms)>=s->startup_ms) {
                transition(s,ST_NORMAL_CONTROL,now);
            }
        }
        break;
    case ST_SERVICE_MANUAL:
        if(!in->commissioned || !in->manual_authorized || !in->manual_requested ||
           !in->sensors_valid || !in->driver_ready || !in->valve_referenced ||
           in->protection_active) {
            transition(s,ST_STANDBY,now); s->request_stop=true;
        } else { s->allow_manual=true; }
        break;
    case ST_PROTECTION_ACTIVE:
        s->request_stop=true;
        if(stable(s,!in->protection_active && in->sensors_valid &&
                  in->driver_ready,now,s->recovery_ms)) {
            transition(s,ST_SENSOR_VALIDATION,now);
        }
        break;
    case ST_FAULT:
    case ST_EMERGENCY:
        s->request_stop=true;
        s->request_backup=s->sm.state==ST_EMERGENCY;
        if(in->acknowledge && !in->run_enable && in->self_test_ok &&
           in->sensors_valid && !in->protection_active) {
            transition(s,ST_SELF_TEST,now);
        }
        break;
    default:
        transition(s,ST_FAULT,now); s->request_stop=true;
        break;
    }
}
