#include "service.h"
#include "bsp_api.h"
void service_process(void){bsp_modbus_process();bsp_usb_service_process();}
arcton_status_t service_command_allowed(access_t a,uint16_t c)
{
    if((unsigned)a>ACCESS_FACTORY) { return ARCTON_E_AUTH; }
    switch(c) {
    case SERVICE_READ_STATUS:case SERVICE_READ_LOGS:return ARCTON_OK;
    case SERVICE_SET_PARAMETERS:return a>=ACCESS_INSTALLER?ARCTON_OK:ARCTON_E_AUTH;
    case SERVICE_MANUAL_VALVE:case SERVICE_CALIBRATE:
        return a>=ACCESS_SERVICE?ARCTON_OK:ARCTON_E_AUTH;
    case SERVICE_FACTORY_RESET:return a==ACCESS_FACTORY?ARCTON_OK:ARCTON_E_AUTH;
    default:return ARCTON_E_INVALID;
    }
    /* Authorization only. Command handlers must ALSO check machine state,
     * bounds, interlocks and explicit confirmation before a mutation. */
}
