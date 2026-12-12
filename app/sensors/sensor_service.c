#include "sensor_service.h"
#include <math.h>
#include <stddef.h>
#include <string.h>
/* Development envelopes; not sensor calibration/range definitions. */
static const sensor_limits_t lim[BSP_SENSOR_COUNT]={
    {0.0F,40.0F,0.15F,2000U},{0.0F,50.0F,0.15F,2000U},
    {-60.0F,120.0F,0.2F,3000U},{-60.0F,120.0F,0.2F,3000U},
    {-60.0F,180.0F,0.2F,3000U},{-40.0F,140.0F,0.2F,3000U}};
void sensor_service_init(sensor_service_t *s)
{
    if(s!=NULL) { memset(s,0,sizeof(*s)); }
}
void sensor_service_update(sensor_service_t *s,uint32_t now)
{
    unsigned i;
    if(s==NULL) { return; }
    for(i=0U;i<BSP_SENSOR_COUNT;++i) {
        float v; uint32_t acquired;
        measurement_t *m=&s->measurement[i];
        if(!bsp_sensor_is_present((bsp_sensor_id_t)i) ||
           !bsp_sensor_sample((bsp_sensor_id_t)i,&v,&acquired) ||
           !isfinite(v) || v<lim[i].minimum || v>lim[i].maximum ||
           (uint32_t)(now-acquired)>=lim[i].stale_ms) {
            m->quality=QUALITY_INVALID; s->initialized[i]=false; continue;
        }
        if(s->initialized[i] && acquired==m->updated_ms) { continue; }
        if(s->initialized[i] && (uint32_t)(acquired-m->updated_ms)>UINT32_MAX/2U) {
            m->quality=QUALITY_INVALID; s->initialized[i]=false; continue;
        }
        s->filtered[i]=s->initialized[i] ?
            s->filtered[i]+(v-s->filtered[i])*lim[i].alpha : v;
        s->initialized[i]=true; m->value=s->filtered[i];
        m->quality=QUALITY_VALID; m->updated_ms=acquired;
    }
}
measurement_t sensor_service_get(const sensor_service_t *s,bsp_sensor_id_t id)
{
    const measurement_t invalid={0.0F,QUALITY_INVALID,0U};
    if(s==NULL || (unsigned)id>=BSP_SENSOR_COUNT) { return invalid; }
    return s->measurement[id];
}
