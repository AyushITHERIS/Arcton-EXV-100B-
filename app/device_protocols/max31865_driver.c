#include "max31865_driver.h"
#include "rtd_conversion.h"
#include <math.h>
#include <string.h>
enum { RTD_THRESHOLDS,RTD_BIAS,RTD_SETTLE,RTD_DIAG,RTD_DIAG_WAIT,
       RTD_DIAG_READ,RTD_CONVERT,RTD_WAIT,RTD_READY_CHECK,RTD_READ,RTD_RETRY };
static uint8_t base(const max31865_driver_t *d)
{
    return (uint8_t)(0x90U|(d->options.reject_50hz?1U:0U));
}
static void failed(max31865_driver_t *d,arcton_status_t error,uint32_t now)
{
    d->sample.quality=QUALITY_INVALID; d->error=error;
    d->state=RTD_RETRY; d->since_ms=now;
}
arcton_status_t max31865_init(max31865_driver_t *d,const max31865_options_t *o,uint32_t now)
{
    if(d==NULL || o==NULL || o->transfer==NULL || !isfinite(o->reference_ohm) ||
       o->reference_ohm<=0.0F || o->low_code==0U || o->high_code>=32767U ||
       o->low_code>=o->high_code || o->settle_ms<11U || o->settle_ms>10000U) {
        return ARCTON_E_INVALID;
    }
    memset(d,0,sizeof(*d)); d->options=*o; d->since_ms=now; return ARCTON_OK;
}
void max31865_process(max31865_driver_t *d,uint32_t now)
{
    uint8_t tx[9]={0},rx[9]={0}; size_t n=0U;
    arcton_status_t result; uint32_t elapsed;
    if(d==NULL || d->options.transfer==NULL) { return; }
    elapsed=now-d->since_ms;
    switch(d->state) {
    case RTD_THRESHOLDS:
        tx[0]=0x83U; tx[1]=(uint8_t)(d->options.high_code>>7U);
        tx[2]=(uint8_t)(d->options.high_code<<1U);
        tx[3]=(uint8_t)(d->options.low_code>>7U);
        tx[4]=(uint8_t)(d->options.low_code<<1U); n=5U; break;
    case RTD_BIAS: tx[0]=0x80U; tx[1]=(uint8_t)(base(d)|2U); n=2U; break;
    case RTD_SETTLE:
        if(elapsed>=d->options.settle_ms) { d->state=RTD_DIAG; }
        return;
    case RTD_DIAG: tx[0]=0x80U; tx[1]=(uint8_t)(base(d)|4U); n=2U; break;
    case RTD_DIAG_WAIT:
        if(elapsed>=1U) { d->state=RTD_DIAG_READ; }
        return;
    case RTD_DIAG_READ: tx[0]=0U; n=9U; break;
    case RTD_CONVERT: tx[0]=0x80U; tx[1]=(uint8_t)(base(d)|0x20U); n=2U; break;
    case RTD_WAIT:
        if(elapsed>=68U) { d->state=RTD_READY_CHECK; }
        return;
    case RTD_READY_CHECK:
        if(elapsed>250U) { failed(d,ARCTON_E_IO,now); return; }
        tx[0]=0U; n=2U; break;
    case RTD_READ:
        if(elapsed>250U) { failed(d,ARCTON_E_IO,now); return; }
        tx[0]=0U; n=9U; break;
    case RTD_RETRY:
        if(elapsed>=1000U) { d->state=RTD_THRESHOLDS; d->since_ms=now; }
        return;
    default: failed(d,ARCTON_E_STATE,now); return;
    }
    result=d->options.transfer(d->options.context,tx,rx,n);
    if(result==ARCTON_E_BUSY) {
        if(elapsed>1000U+d->options.settle_ms) { failed(d,ARCTON_E_IO,now); }
        return;
    }
    if(result!=ARCTON_OK) { failed(d,result,now); return; }
    switch(d->state) {
    case RTD_THRESHOLDS: d->state=RTD_BIAS; break;
    case RTD_BIAS: d->state=RTD_SETTLE; d->since_ms=now; break;
    case RTD_DIAG: d->state=RTD_DIAG_WAIT; d->since_ms=now; break;
    case RTD_DIAG_READ:
        d->faults=rx[8];
        if(rx[1]!=base(d) || d->faults!=0U ||
           rx[4]!=(uint8_t)(d->options.high_code>>7U) ||
           rx[5]!=(uint8_t)(d->options.high_code<<1U) ||
           rx[6]!=(uint8_t)(d->options.low_code>>7U) ||
           rx[7]!=(uint8_t)(d->options.low_code<<1U)) {
            failed(d,ARCTON_E_IO,now);
        } else { d->state=RTD_CONVERT; }
        break;
    case RTD_CONVERT: d->state=RTD_WAIT; d->since_ms=now; break;
    case RTD_READY_CHECK:
        if((rx[1]&0x20U)!=0U) { break; }
        if(rx[1]!=base(d)) { failed(d,ARCTON_E_IO,now); }
        else { d->state=RTD_READ; }
        break;
    case RTD_READ:
        d->faults=rx[8];
        if(rx[1]!=base(d)) { failed(d,ARCTON_E_IO,now); break; }
        result=max31865_decode_pt1000((uint16_t)((uint16_t)rx[2]<<8U)|rx[3],
            d->faults,d->options.reference_ohm,&d->sample.value);
        if(result!=ARCTON_OK) { failed(d,result,now); }
        else {
            d->sample.quality=QUALITY_VALID; d->sample.updated_ms=now;
            d->error=ARCTON_OK; d->state=RTD_DIAG; d->since_ms=now;
        }
        break;
    default: break;
    }
}
