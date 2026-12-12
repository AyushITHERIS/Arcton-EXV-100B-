#ifndef ARCTON_RTD_CONVERSION_H
#define ARCTON_RTD_CONVERSION_H
#include "app_types.h"
/* IEC alpha .00385 platinum curve. Raw word includes fault LSB.
 * Caller enforces acquisition freshness and reads fault status coherently. */
arcton_status_t pt1000_resistance_to_c(float ohm,float *temperature);
arcton_status_t max31865_decode_pt1000(uint16_t raw,uint8_t faults,float reference,float *temperature);
#endif
