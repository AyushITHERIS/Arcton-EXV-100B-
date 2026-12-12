#ifndef ARCTON_CONTROLLER_SEQUENCE_H
#define ARCTON_CONTROLLER_SEQUENCE_H
#include "state_machine.h"

/** Explicit observations; false is the conservative value for readiness. */
typedef struct {
    bool commissioned, self_test_ok, sensors_valid, driver_ready;
    bool valve_referenced, homing_failed, run_enable, compressor_running;
    bool interlock_ok, emergency, protection_active, fatal_fault;
    bool acknowledge, manual_authorized, manual_requested;
} sequence_inputs_t;

typedef struct {
    controller_sm_t sm;
    uint32_t startup_ms, validation_ms, recovery_ms, initialization_timeout_ms;
    uint32_t healthy_since_ms;
    bool healthy_timing;
    bool request_home, request_driver_init, allow_auto, allow_manual;
    bool request_stop, request_backup;
} controller_sequence_t;

/** Initialize a new sequence with invalid valve reference. */
void controller_sequence_init(controller_sequence_t *s, uint32_t now);
/** Advance from explicit observations; each call executes at most one transition. */
void controller_sequence_update(controller_sequence_t *s,
                                const sequence_inputs_t *in, uint32_t now);
#endif
