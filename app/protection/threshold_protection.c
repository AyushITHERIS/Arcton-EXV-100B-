#include "threshold_protection.h"
#include <math.h>
#include <stddef.h>

protection_transition_t threshold_protection_update(protection_channel_t *c,
    const protection_rule_t *r,float value,bool valid,bool acknowledge,uint32_t now)
{
    bool trip,recovered;
    if(c==NULL || r==NULL || !isfinite(r->threshold) || !isfinite(r->hysteresis) ||
       r->hysteresis<0.0F || (r->direction!=LIMIT_HIGH && r->direction!=LIMIT_LOW) ||
       r->entry_delay_ms>0x7FFFFFFFUL || r->recovery_delay_ms>0x7FFFFFFFUL) {
        return PROTECTION_INVALID;
    }
    if(!r->enabled) {
        c->entry_pending=false; c->recovery_pending=false;
        if(c->active) { c->active=false; return PROTECTION_EXITED; }
        return PROTECTION_UNCHANGED;
    }
    if(!valid || !isfinite(value)) {
        c->entry_pending=false; c->recovery_pending=false;
        return PROTECTION_INVALID; /* Caller raises sensor fault; never clears active alarm. */
    }
    trip=r->direction==LIMIT_HIGH ? value>=r->threshold : value<=r->threshold;
    recovered=r->direction==LIMIT_HIGH ? value<r->threshold-r->hysteresis :
                                        value>r->threshold+r->hysteresis;
    if(!c->active) {
        if(!trip) { c->entry_pending=false; return PROTECTION_UNCHANGED; }
        if(!c->entry_pending) { c->entry_pending=true; c->entry_since_ms=now; }
        if((uint32_t)(now-c->entry_since_ms)>=r->entry_delay_ms) {
            c->active=true; c->entry_pending=false; return PROTECTION_ENTERED;
        }
    } else {
        if(!recovered) { c->recovery_pending=false; return PROTECTION_UNCHANGED; }
        if(!c->recovery_pending) { c->recovery_pending=true; c->recovery_since_ms=now; }
        if((uint32_t)(now-c->recovery_since_ms)>=r->recovery_delay_ms &&
           (!r->latching || acknowledge)) {
            c->active=false; c->recovery_pending=false; return PROTECTION_EXITED;
        }
    }
    return PROTECTION_UNCHANGED;
}
