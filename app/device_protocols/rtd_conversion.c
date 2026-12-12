#include "rtd_conversion.h"
#include <math.h>
#include <stddef.h>
static float resistance(float t)
{
    float ratio=1.0F+3.90830e-3F*t-5.77500e-7F*t*t;
    if(t<0.0F) { ratio-=4.18301e-12F*(t-100.0F)*t*t*t; }
    return 1000.0F*ratio;
}
arcton_status_t pt1000_resistance_to_c(float ohm,float *temperature)
{
    float low=-200.0F,high=850.0F; unsigned i;
    if(temperature==NULL || !isfinite(ohm)) { return ARCTON_E_INVALID; }
    if(ohm<resistance(low) || ohm>resistance(high)) { return ARCTON_E_RANGE; }
    /* Monotonic curve; fixed iteration count bounds execution time. */
    for(i=0U;i<24U;++i) {
        float middle=low+(high-low)*0.5F;
        if(resistance(middle)<ohm) { low=middle; } else { high=middle; }
    }
    *temperature=low+(high-low)*0.5F; return ARCTON_OK;
}
arcton_status_t max31865_decode_pt1000(uint16_t raw,uint8_t faults,float reference,float *temperature)
{
    uint16_t code=(uint16_t)(raw>>1U);
    if(temperature==NULL || !isfinite(reference) || reference<=0.0F) { return ARCTON_E_INVALID; }
    if((raw&1U)!=0U || faults!=0U) { return ARCTON_E_IO; }
    if(code==0U || code==0x7FFFU) { return ARCTON_E_RANGE; }
    return pt1000_resistance_to_c((float)code*reference/32768.0F,temperature);
}
