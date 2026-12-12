#ifndef ARCTON_TMC2209_PROTOCOL_H
#define ARCTON_TMC2209_PROTOCOL_H
#include "app_types.h"
#include <stddef.h>
/* Codec only: transport removes echo, enforces turnaround/timeouts and verifies
 * writes via IFCNT/readback. Never treat a transmitted write as acknowledged. */
uint8_t tmc2209_crc(const uint8_t *data,size_t length);
arcton_status_t tmc2209_read_request(uint8_t slave,uint8_t reg,uint8_t out[4]);
arcton_status_t tmc2209_write_request(uint8_t slave,uint8_t reg,uint32_t value,uint8_t out[8]);
arcton_status_t tmc2209_read_reply(uint8_t reg,const uint8_t *frame,size_t length,uint32_t *value);
bool tmc2209_write_count_matches(uint8_t before,uint8_t after,uint8_t writes);
#endif
