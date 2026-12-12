#ifndef ARCTON_CONFIG_H
#define ARCTON_CONFIG_H
#include "app_types.h"
#define ARCTON_CONFIG_SCHEMA 2U
enum { PARAM_TARGET, PARAM_STARTUP, PARAM_DEADBAND, PARAM_KP, PARAM_KI, PARAM_KD,
       PARAM_RATE, PARAM_ADAPT, PARAM_LOG, PARAM_TEMP, PARAM_PRESSURE, PARAM_COUNT };
typedef struct { const char *label; uint16_t min,max,scale; access_t role; } parameter_t;
extern const parameter_t parameters[PARAM_COUNT];
typedef struct {
    uint32_t magic;
    uint16_t schema, refrigerant_id, valve_id;
    float target_superheat_k;
    uint32_t crc;
    uint16_t overrides, values[PARAM_COUNT];
} arcton_config_t;
void config_defaults(arcton_config_t *c);
bool config_is_valid(const arcton_config_t *c);
arcton_status_t config_load(arcton_config_t *c);
arcton_status_t config_save_atomic(const arcton_config_t *c);
/* Zero-initialize once. Process performs at most one bounded storage operation.
 * Candidate is private until status==OK and pending==false. */
typedef struct {
    arcton_config_t candidate;
    uint8_t slots[2][64], record[64], verify[64], phase;
    uint32_t address, sequence;
    arcton_status_t status;
    bool pending;
} config_save_t;
arcton_status_t config_save_begin(config_save_t *s, const arcton_config_t *c);
void config_save_process(config_save_t *s);
#endif
