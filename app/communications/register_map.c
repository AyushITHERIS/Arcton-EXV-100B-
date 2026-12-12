#include "register_map.h"
#include <math.h>
#include <stddef.h>
typedef struct { arcton_snapshot_t view; access_t access; } session_t;
static uint8_t write_target(void *ctx,uint16_t start,uint16_t count,const uint16_t *words)
{
    session_t *session=ctx;
    if(count!=1U) { return 2U; }
    arcton_status_t result;
    if(start==9U) {
        if(words[0]%10U) { return 3U; }
        result=arcton_request_target(session->access,words[0]/10U);
    } else if(start>=100U && start<100U+PARAM_COUNT) {
        result=arcton_request_parameter(session->access,start-100U,words[0]);
    } else { return 2U; }
    switch(result) {
    case ARCTON_OK: return 0U;
    case ARCTON_E_RANGE: return 3U;
    case ARCTON_E_AUTH: return 1U;
    default: return 6U;
    }
}
size_t arcton_modbus_frame(uint8_t address,access_t access,const uint8_t *rx,
                          size_t length,uint8_t *tx,size_t capacity)
{
    session_t session;
    modbus_server_t server={address,&session,arcton_register_read,write_target};
    if(rx==NULL || !length || !rx[0]) { return 0U; }
    session.access=access;
    arcton_app_snapshot(&session.view);
    return modbus_handle(&server,rx,length,tx,capacity);
}
static uint16_t scaled(float x,bool valid)
{
    float value=x*100.0F;
    if(!valid || !isfinite(value) || value<-32767.0F || value>32767.0F) { return 0x8000U; }
    return (uint16_t)(int16_t)lroundf(value);
}
uint8_t arcton_register_read(void *context,bool inputs,uint16_t start,
                              uint16_t count,uint16_t *words)
{
    const arcton_snapshot_t *s=context;
    uint16_t r[16];unsigned i;
    if(s==NULL || words==NULL) { return 4U; }
    if(!inputs && start>=100U && count && (uint32_t)start+count<=100U+PARAM_COUNT) {
        for(i=0;i<count;i++) { words[i]=s->settings[start-100U+i]; }
        return 0U;
    }
    if(!inputs || count==0U || (uint32_t)start+count>16U) { return 2U; }
    r[0]=1U;r[1]=(uint16_t)s->state;
    r[2]=(uint16_t)((s->measurement_valid?1U:0U)|(s->referenced?2U:0U)|
                   (s->policy_valid?4U:0U)|(s->backup_requested?8U:0U));
    r[3]=(uint16_t)(s->alarm_mask>>16U);r[4]=(uint16_t)s->alarm_mask;
    r[5]=scaled(s->pressure.value,s->pressure.quality==QUALITY_VALID);
    r[6]=scaled(s->suction_temperature.value,s->suction_temperature.quality==QUALITY_VALID);
    r[7]=scaled(s->saturation_c,s->measurement_valid);
    r[8]=scaled(s->actual_superheat_k,s->measurement_valid);
    r[9]=scaled(s->target_superheat_k,s->policy_valid);
    r[10]=s->referenced?(uint16_t)((uint32_t)s->position_steps>>16U):0xFFFFU;
    r[11]=s->referenced?(uint16_t)s->position_steps:0xFFFFU;
    r[12]=(uint16_t)s->motion;r[13]=s->timing_fault?1U:0U;
    r[14]=s->driver_init_requested?1U:0U;r[15]=0U;
    for(i=0U;i<count;++i) { words[i]=r[start+i]; }
    return 0U;
}
