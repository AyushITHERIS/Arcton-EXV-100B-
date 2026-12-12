#ifndef ARCTON_MODBUS_RTU_H
#define ARCTON_MODBUS_RTU_H
#include "app_types.h"
#include <stddef.h>
#define MODBUS_ADU_MAX 256U
/* Return 0 on success or Modbus exception 1..4/6. Write callback MUST validate
 * whole range/permissions before any mutation; broadcast has same authorization. */
typedef uint8_t (*modbus_read_fn)(void *,bool,uint16_t,uint16_t,uint16_t *);
typedef uint8_t (*modbus_write_fn)(void *,uint16_t,uint16_t,const uint16_t *);
typedef struct {
    uint8_t address;
    void *context;
    modbus_read_fn read;
    modbus_write_fn write;
} modbus_server_t;
uint16_t modbus_crc16(const uint8_t *data,size_t size);
/* Complete CRC-bearing frame after >=t3.5 silence. 0 = silent discard/broadcast.
 * Buffers must not overlap. capacity >=256; no callbacks on malformed requests. */
size_t modbus_handle(const modbus_server_t *s,const uint8_t *rx,size_t n,
                     uint8_t *tx,size_t capacity);
typedef struct {
    uint8_t bytes[MODBUS_ADU_MAX];
    size_t size;
    uint32_t last_us,t15_us,t35_us;
    bool receiving,invalid;
} modbus_receiver_t;
bool modbus_receiver_init(modbus_receiver_t *r,uint32_t baud,uint8_t bits);
/* Single-owner API, feed bytes in arrival order with hardware timestamps.
 * Call take BEFORE push when a t3.5 gap occurs; consume returned frame immediately. */
void modbus_receiver_push(modbus_receiver_t *r,uint8_t byte,uint32_t now_us);
size_t modbus_receiver_take(modbus_receiver_t *r,uint32_t now_us,uint8_t out[256]);
#endif
