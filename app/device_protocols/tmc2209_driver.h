#ifndef ARCTON_TMC2209_DRIVER_H
#define ARCTON_TMC2209_DRIVER_H
#include "tmc2209_protocol.h"
/* Transport owns PDN_UART turnaround/echo. E_BUSY means same transaction pending;
 * return OK only when TX complete and exactly expected response bytes received.
 * No blocking waits. Request and reply storage remain stable between calls. */
typedef arcton_status_t (*tmc_uart_fn)(void *,const uint8_t *,uint16_t,uint8_t *,uint16_t);
typedef struct { uint8_t reg; uint32_t value,readback_mask; } tmc_setting_t;
typedef struct {
    void *context;tmc_uart_fn exchange;
    tmc_setting_t settings[12];
    uint8_t address,count,index,state,ifcnt,tx[8],rx[8],tx_size,rx_size;
    uint32_t since_ms,last_status_ms,drv_status;
    bool ready,transaction,warning;
    arcton_status_t error;
} tmc2209_driver_t;
/* Motor MUST be disabled before init; this module never enables it. Register
 * values/current scaling must be derived from the qualified board/valve profile.
 * Allows no OTP/factory-trim writes. Setup must include GCONF, IHOLD_IRUN, CHOPCONF. */
arcton_status_t tmc2209_driver_init(tmc2209_driver_t *,void *,tmc_uart_fn,uint8_t,
                                   const tmc_setting_t *,uint8_t,uint32_t);
void tmc2209_driver_process(tmc2209_driver_t *,uint32_t);
bool tmc2209_driver_ready(const tmc2209_driver_t *,uint32_t);
#endif
