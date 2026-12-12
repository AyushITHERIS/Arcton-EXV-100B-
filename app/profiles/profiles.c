#include "profiles.h"
#include <math.h>
#include <stddef.h>
#include "pt_data.inc"
const refrigerant_profile_t *refrigerant_lookup(uint16_t id)
{
    for(unsigned n=0;n<ARCTON_ARRAY_LEN(library);n++) {
        const refrigerant_profile_t *r=&library[n];
        if(r->id!=id || !refrigerant_profile_is_valid(r)) { continue; }
        uint32_t crc=UINT32_MAX;
        for(unsigned side=0;side<2;side++) {
            const uint8_t *data=(const uint8_t *)(side?r->bubble:r->dew);
            for(unsigned i=0;i<sizeof(pt_point_t)*r->point_count;i++) {
                crc^=data[i];
                for(unsigned j=0;j<8;j++) { crc=(crc>>1)^((crc&1)?0xEDB88320U:0U); }
            }
        }
        return ~crc==r->crc?r:NULL;
    }
    return NULL;
}

static bool table_ok(const pt_point_t *t, uint8_t n)
{
    uint8_t i;
    if (n < 2U || n > ARCTON_PT_POINTS) { return false; }
    for (i=0U; i<n; ++i) {
        if (!isfinite(t[i].pressure_bar) || !isfinite(t[i].temperature_c)) { return false; }
        if (i>0U && (t[i].pressure_bar<=t[i-1U].pressure_bar ||
                     t[i].temperature_c<t[i-1U].temperature_c)) { return false; }
    }
    return true;
}
bool refrigerant_profile_is_valid(const refrigerant_profile_t *p)
{
    return p != NULL && p->pressure_reference == PRESSURE_ABSOLUTE &&
           table_ok(p->dew,p->point_count) && table_ok(p->bubble,p->point_count) &&
           p->dew[0].pressure_bar>0.0F && p->bubble[0].pressure_bar>0.0F;
}
bool valve_profile_is_valid(const valve_profile_t *p)
{
    return p!=NULL && p->total_steps>0U && p->max_steps<=p->total_steps &&
           p->min_steps<=p->max_steps && p->max_step_rate_hz>0U &&
           p->max_step_rate_hz<=100000U && p->home_max_steps>=p->total_steps &&
           isfinite(p->run_current_a) && isfinite(p->hold_current_a) &&
           p->run_current_a>0.0F && p->hold_current_a>=0.0F &&
           p->hold_current_a<=p->run_current_a;
}
arcton_status_t refrigerant_saturation_c(const refrigerant_profile_t *p,
                                        saturation_side_t side, float x, float *y)
{
    const pt_point_t *t; uint8_t i;
    if (!refrigerant_profile_is_valid(p) || y==NULL || !isfinite(x) ||
        (side!=SATURATION_DEW && side!=SATURATION_BUBBLE)) { return ARCTON_E_INVALID; }
    t=side==SATURATION_BUBBLE ? p->bubble : p->dew;
    if (x<t[0].pressure_bar || x>t[p->point_count-1U].pressure_bar) { return ARCTON_E_RANGE; }
    for(i=1U; i<p->point_count; ++i) {
        if(x<=t[i].pressure_bar) {
            *y=t[i-1U].temperature_c+(x-t[i-1U].pressure_bar)*
                (t[i].temperature_c-t[i-1U].temperature_c)/
                (t[i].pressure_bar-t[i-1U].pressure_bar);
            return isfinite(*y) ? ARCTON_OK : ARCTON_E_RANGE;
        }
    }
    return ARCTON_E_RANGE;
}
