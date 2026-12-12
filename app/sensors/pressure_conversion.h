#ifndef ARCTON_PRESSURE_CONVERSION_H
#define ARCTON_PRESSURE_CONVERSION_H
#include "app_types.h"
typedef enum { TRANSDUCER_ABSOLUTE,TRANSDUCER_GAUGE,TRANSDUCER_SEALED_GAUGE } transducer_reference_t;
typedef struct {
    float minimum_bar,maximum_bar,ratio_low,ratio_high;
    float input_voltage_gain; /* sensor voltage / ADC pin voltage */
    float diagnostic_ratio_low,diagnostic_ratio_high;
    transducer_reference_t reference;
} pressure_calibration_t;
/* supply is measured sensor excitation, NOT an assumed constant 5 V.
 * reference_bar: ambient absolute pressure for gauge, specified sealed-reference
 * pressure for sealed gauge, zero for absolute. All inputs from coherent samples. */
arcton_status_t pressure_from_adc(const pressure_calibration_t *,uint16_t raw,
    uint16_t full_scale,float adc_reference_v,float supply_v,float reference_bar,
    float *absolute_bar);
#endif
