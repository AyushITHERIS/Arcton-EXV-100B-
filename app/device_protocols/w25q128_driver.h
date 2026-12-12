#ifndef ARCTON_W25Q128_DRIVER_H
#define ARCTON_W25Q128_DRIVER_H
#include "app_types.h"
#include <stddef.h>
typedef arcton_status_t (*nor_spi_fn)(void *,const uint8_t *,uint8_t *,size_t);
typedef struct {
    void *context; nor_spi_fn transfer; uint32_t (*time_ms)(void);
    uint8_t state,operation;
    bool identified;
    uint32_t address,length,started_ms,verify_offset;
    uint8_t expected[256];
} w25q128_t;
arcton_status_t w25q128_init(w25q128_t *,void *,nor_spi_fn,uint32_t (*)(void));
/* Journal-compatible retry APIs. Single owner; same operation arguments on
 * every E_BUSY retry. One short CS transaction per call, no erase/program waits.
 * Program is single-page only. All modifications are read-back verified.
 * Latched failure requires explicit re-init; no automatic unlock/protection edits. */
arcton_status_t w25q128_read(void *,uint32_t,void *,uint32_t);
arcton_status_t w25q128_program(void *,uint32_t,const void *,uint32_t);
arcton_status_t w25q128_erase(void *,uint32_t,uint32_t);
#endif
