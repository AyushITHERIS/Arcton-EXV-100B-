#ifndef ARCTON_APP_TYPES_H
#define ARCTON_APP_TYPES_H
#include <stdbool.h>
#include <stdint.h>

#define ARCTON_ARRAY_LEN(a) (sizeof(a) / sizeof((a)[0]))
typedef enum { ARCTON_OK = 0, ARCTON_E_INVALID, ARCTON_E_RANGE, ARCTON_E_STATE,
               ARCTON_E_IO, ARCTON_E_CRC, ARCTON_E_BUSY, ARCTON_E_AUTH } arcton_status_t;
typedef enum { QUALITY_INVALID, QUALITY_WARNING, QUALITY_VALID } quality_t;
typedef struct { float value; quality_t quality; uint32_t updated_ms; } measurement_t;
typedef enum { ACCESS_OPERATOR, ACCESS_INSTALLER, ACCESS_SERVICE, ACCESS_FACTORY } access_t;
#endif
