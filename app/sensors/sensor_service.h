#ifndef ARCTON_SENSOR_SERVICE_H
#define ARCTON_SENSOR_SERVICE_H
#include "app_types.h"
#include "bsp_api.h"
typedef struct { float minimum, maximum, alpha; uint32_t stale_ms; } sensor_limits_t;
typedef struct { measurement_t measurement[BSP_SENSOR_COUNT]; float filtered[BSP_SENSOR_COUNT]; bool initialized[BSP_SENSOR_COUNT]; } sensor_service_t;
void sensor_service_init(sensor_service_t *s);
void sensor_service_update(sensor_service_t *s, uint32_t now_ms);
measurement_t sensor_service_get(const sensor_service_t *s, bsp_sensor_id_t id);
#endif
