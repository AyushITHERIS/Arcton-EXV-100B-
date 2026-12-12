#include "pressure_conversion.h"
#include <math.h>
#include <stddef.h>
arcton_status_t pressure_from_adc(const pressure_calibration_t *c,uint16_t raw,
    uint16_t full,float vref,float supply,float reference,float *out)
{
    float ratio,p;
    if(c==NULL || out==NULL || full==0U || !isfinite(vref) || vref<=0.0F ||
       !isfinite(supply) || supply<4.5F || supply>5.5F || !isfinite(reference) ||
       reference<0.0F || !isfinite(c->minimum_bar) || !isfinite(c->maximum_bar) ||
       c->minimum_bar>=c->maximum_bar || !isfinite(c->input_voltage_gain) ||
       c->input_voltage_gain<=0.0F || !isfinite(c->ratio_low) || !isfinite(c->ratio_high) ||
       c->ratio_low<=0.0F || c->ratio_high>=1.0F || c->ratio_low>=c->ratio_high ||
       !isfinite(c->diagnostic_ratio_low) || !isfinite(c->diagnostic_ratio_high) ||
       c->diagnostic_ratio_low<0.0F || c->diagnostic_ratio_low>=c->ratio_low ||
       c->diagnostic_ratio_high<=c->ratio_high || c->diagnostic_ratio_high>1.0F ||
       (unsigned)c->reference>TRANSDUCER_SEALED_GAUGE ||
       (c->reference==TRANSDUCER_ABSOLUTE && reference!=0.0F) ||
       (c->reference!=TRANSDUCER_ABSOLUTE && reference<=0.0F)) { return ARCTON_E_INVALID; }
    if(raw==0U || raw>=full) { return ARCTON_E_RANGE; }
    ratio=(float)raw/(float)full*vref*c->input_voltage_gain/supply;
    if(!isfinite(ratio) || ratio<=c->diagnostic_ratio_low || ratio>=c->diagnostic_ratio_high) {
        return ARCTON_E_IO;
    }
    if(ratio<c->ratio_low || ratio>c->ratio_high) { return ARCTON_E_RANGE; }
    p=c->minimum_bar+(ratio-c->ratio_low)*(c->maximum_bar-c->minimum_bar)/
        (c->ratio_high-c->ratio_low)+reference;
    if(!isfinite(p) || p<=0.0F) { return ARCTON_E_RANGE; }
    *out=p;return ARCTON_OK;
}
