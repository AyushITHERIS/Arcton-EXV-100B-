#include "state_machine.h"
void controller_sm_init(controller_sm_t *s,uint32_t n){s->state=ST_POWER_UP;s->entered_ms=n;}
void controller_sm_transition(controller_sm_t *s,controller_state_t x,uint32_t n){s->state=x;s->entered_ms=n;}
