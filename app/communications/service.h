#ifndef ARCTON_SERVICE_H
#define ARCTON_SERVICE_H
#include "app_types.h"
typedef enum { SERVICE_READ_STATUS=1,SERVICE_READ_LOGS=2,
               SERVICE_SET_PARAMETERS=100,SERVICE_MANUAL_VALVE=101,
               SERVICE_CALIBRATE=102,SERVICE_FACTORY_RESET=200 } service_command_t;
void service_process(void);
arcton_status_t service_command_allowed(access_t access,uint16_t command);
#endif
