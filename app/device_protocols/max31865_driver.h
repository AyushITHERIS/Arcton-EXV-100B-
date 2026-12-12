#ifndef ARCTON_MAX31865_DRIVER_H
#define ARCTON_MAX31865_DRIVER_H
#include "app_types.h"
#include <stddef.h>
/* Transfer one CS-bounded transaction. Must return promptly; E_BUSY means no
 * transaction started. SPI mode 1/3 <=5 MHz, CS setup/hold per datasheet. */
typedef arcton_status_t (*rtd_spi_fn)(void *,const uint8_t *,uint8_t *,size_t);
typedef struct {
    rtd_spi_fn transfer; void *context;
    float reference_ohm;
    uint16_t low_code,high_code; /* 15-bit codes, no fault bit */
    uint32_t settle_ms; /* >=11 AND >=10.5*actual analog RC time constant */
    bool reject_50hz;
} max31865_options_t;
typedef struct {
    max31865_options_t options;
    measurement_t sample;
    uint32_t since_ms;
    uint8_t state,faults;
    arcton_status_t error;
} max31865_driver_t;
arcton_status_t max31865_init(max31865_driver_t *,const max31865_options_t *,uint32_t);
void max31865_process(max31865_driver_t *,uint32_t);
#endif
