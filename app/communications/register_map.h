#ifndef ARCTON_REGISTER_MAP_H
#define ARCTON_REGISTER_MAP_H
#include "modbus_rtu.h"
#include "app.h"
/* Context points at an immutable snapshot for the WHOLE transaction.
 * Version1 telemetry offsets0..15, FC04. No implicit runtime write privileges. */
uint8_t arcton_register_read(void *context,bool inputs,uint16_t start,
                              uint16_t count,uint16_t *words);
/* Local authenticated access supplied by the caller. Writes acknowledge
 * acceptance only. Read FC04 offset 9 after asynchronous commit. */
size_t arcton_modbus_frame(uint8_t address,access_t access,const uint8_t *rx,
                          size_t length,uint8_t *tx,size_t capacity);
#endif
