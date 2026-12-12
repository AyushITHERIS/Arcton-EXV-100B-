#ifndef ARCTON_PROFILES_H
#define ARCTON_PROFILES_H
#include "app_types.h"
#define ARCTON_PT_POINTS 41U
typedef enum { PRESSURE_ABSOLUTE, PRESSURE_GAUGE } pressure_reference_t;
typedef enum { SATURATION_DEW, SATURATION_BUBBLE } saturation_side_t;
typedef struct { float pressure_bar; float temperature_c; } pt_point_t;
typedef struct {
  uint16_t id, version; uint32_t crc; pressure_reference_t pressure_reference;
  saturation_side_t default_side; uint8_t point_count; pt_point_t dew[ARCTON_PT_POINTS];
  pt_point_t bubble[ARCTON_PT_POINTS];
  char name[16];
} refrigerant_profile_t;
const refrigerant_profile_t *refrigerant_lookup(uint16_t id);
typedef struct { uint16_t id, version, total_steps; uint32_t crc, max_step_rate_hz;
  float run_current_a, hold_current_a; bool opening_is_positive; uint16_t home_max_steps;
  uint16_t min_steps, max_steps; } valve_profile_t;
arcton_status_t refrigerant_saturation_c(const refrigerant_profile_t *p, saturation_side_t side,
                                         float pressure_bar, float *temperature_c);
bool refrigerant_profile_is_valid(const refrigerant_profile_t *p);
bool valve_profile_is_valid(const valve_profile_t *p);
#endif
