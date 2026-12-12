#ifndef ARCTON_THRESHOLD_PROTECTION_H
#define ARCTON_THRESHOLD_PROTECTION_H
#include "app_types.h"

typedef enum { LIMIT_HIGH, LIMIT_LOW } limit_direction_t;
typedef enum { ACTION_NONE, ACTION_LIMIT_OPENING, ACTION_LIMIT_CLOSING,
               ACTION_STOP, ACTION_APPLICATION_SAFE } protection_action_t;
typedef struct {
    bool enabled, latching;
    limit_direction_t direction;
    float threshold, hysteresis;
    uint32_t entry_delay_ms, recovery_delay_ms;
    protection_action_t action;
} protection_rule_t;
typedef struct {
    bool active, entry_pending, recovery_pending;
    uint32_t entry_since_ms, recovery_since_ms;
} protection_channel_t;
typedef enum { PROTECTION_UNCHANGED, PROTECTION_ENTERED, PROTECTION_EXITED,
               PROTECTION_INVALID } protection_transition_t;
/** Hysteresis/delay logic used independently for MOP, LOP, LowSH and HighSH. */
protection_transition_t threshold_protection_update(protection_channel_t *c,
    const protection_rule_t *r,float value,bool valid,bool acknowledge,uint32_t now);
#endif
