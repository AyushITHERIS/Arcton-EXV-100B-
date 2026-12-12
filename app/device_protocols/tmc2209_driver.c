#include "tmc2209_driver.h"
#include <string.h>
enum { T_IDENTIFY,T_CLEAR,T_COUNTER,T_WRITE,T_VERIFY_COUNT,T_READBACK,
       T_GSTAT,T_STATUS,T_IDLE,T_FAILED };
static void fail(tmc2209_driver_t *d,arcton_status_t e)
{ d->error=e;d->state=T_FAILED;d->ready=false;d->transaction=false; }
static bool writable(uint8_t r)
{
    return r==0U || r==3U || r==0x10U || r==0x11U || r==0x13U || r==0x14U ||
           r==0x40U || r==0x42U || r==0x6CU || r==0x70U;
}
arcton_status_t tmc2209_driver_init(tmc2209_driver_t *d,void *ctx,tmc_uart_fn io,
                                   uint8_t address,const tmc_setting_t *settings,
                                   uint8_t count,uint32_t now)
{
    unsigned i,j;bool g=false,current=false,chop=false;
    if(d!=NULL) { d->ready=false;d->state=T_FAILED;d->error=ARCTON_E_INVALID; }
    if(d==NULL || io==NULL || settings==NULL || count<3U || count>12U || address>3U) {
        return ARCTON_E_INVALID;
    }
    for(i=0U;i<count;++i) {
        uint8_t reg=settings[i].reg;
        if(!writable(reg) || (settings[i].readback_mask!=0U &&
           reg!=0U && reg!=0x6CU && reg!=0x70U)) { return ARCTON_E_INVALID; }
        for(j=0U;j<i;++j) { if(settings[j].reg==reg) { return ARCTON_E_INVALID; } }
        if(reg==0U) {
            /* UART-selected microsteps/current; disallow test mode/internal Rsense. */
            if((settings[i].value&0xC0U)!=0xC0U || (settings[i].value&0x203U)!=0U ||
               (settings[i].readback_mask&0xC3U)!=0xC3U) { return ARCTON_E_INVALID; }
            g=true;
        }
        if(reg==0x10U) { current=true; }
        if(reg==0x6CU) {
            if((settings[i].value&15U)==0U || settings[i].readback_mask==0U) {
                return ARCTON_E_INVALID;
            }
            chop=true;
        }
    }
    if(!g || !current || !chop) { return ARCTON_E_INVALID; }
    memset(d,0,sizeof(*d));d->context=ctx;d->exchange=io;d->address=address;
    d->count=count;d->since_ms=now;memcpy(d->settings,settings,count*sizeof(*settings));
    return ARCTON_OK;
}
static arcton_status_t transfer(tmc2209_driver_t *d,bool write,uint8_t reg,
                                uint32_t value,uint32_t *out,uint32_t now)
{
    arcton_status_t s;
    if(!d->transaction) {
        if(write) { s=tmc2209_write_request(d->address,reg,value,d->tx); }
        else { s=tmc2209_read_request(d->address,reg,d->tx); }
        if(s!=ARCTON_OK) { return s; }
        d->tx_size=write?8U:4U;d->rx_size=write?0U:8U;
        d->since_ms=now;d->transaction=true;memset(d->rx,0,sizeof(d->rx));
    }
    if((uint32_t)(now-d->since_ms)>100U) { return ARCTON_E_IO; }
    s=d->exchange(d->context,d->tx,d->tx_size,d->rx,d->rx_size);
    if(s==ARCTON_E_BUSY) { return s; }
    d->transaction=false;
    if(s!=ARCTON_OK || write) { return s; }
    return tmc2209_read_reply(reg,d->rx,8U,out);
}
void tmc2209_driver_process(tmc2209_driver_t *d,uint32_t now)
{
    arcton_status_t result;uint32_t value=0U;
    uint8_t reg=0U;bool write=false;uint32_t wanted=0U;
    if(d==NULL || d->exchange==NULL || d->state==T_FAILED) { return; }
    if(d->state==T_IDLE) {
        if((uint32_t)(now-d->last_status_ms)>=100U) { d->state=T_GSTAT; }
        else { return; }
    }
    switch(d->state) {
    case T_IDENTIFY:reg=6U;break;
    case T_CLEAR:reg=1U;write=true;wanted=7U;break;
    case T_COUNTER:case T_VERIFY_COUNT:reg=2U;break;
    case T_WRITE:reg=d->settings[d->index].reg;wanted=d->settings[d->index].value;write=true;break;
    case T_READBACK:reg=d->settings[d->index].reg;break;
    case T_GSTAT:reg=1U;break;
    case T_STATUS:reg=0x6FU;break;
    default:fail(d,ARCTON_E_STATE);return;
    }
    result=transfer(d,write,reg,wanted,&value,now);
    if(result==ARCTON_E_BUSY) { return; }
    if(result!=ARCTON_OK) { fail(d,result);return; }
    switch(d->state) {
    case T_IDENTIFY:
        if((value>>24U)!=0x21U) { fail(d,ARCTON_E_IO); }
        else { d->state=T_CLEAR; } break;
    case T_CLEAR:d->state=T_COUNTER;break;
    case T_COUNTER:d->ifcnt=(uint8_t)value;d->state=T_WRITE;break;
    case T_WRITE:d->state=T_VERIFY_COUNT;break;
    case T_VERIFY_COUNT:
        if(!tmc2209_write_count_matches(d->ifcnt,(uint8_t)value,1U)) { fail(d,ARCTON_E_IO);break; }
        d->ifcnt=(uint8_t)value;
        if(d->settings[d->index].readback_mask!=0U) { d->state=T_READBACK; }
        else if(++d->index==d->count) { d->state=T_GSTAT; }
        else { d->state=T_WRITE; }
        break;
    case T_READBACK:
        if(((value^d->settings[d->index].value)&d->settings[d->index].readback_mask)!=0U) {
            fail(d,ARCTON_E_IO);
        } else if(++d->index==d->count) { d->state=T_GSTAT; }
        else { d->state=T_WRITE; } break;
    case T_GSTAT:
        if((value&7U)!=0U) { fail(d,ARCTON_E_IO); }
        else { d->state=T_STATUS; } break;
    case T_STATUS:
        d->drv_status=value;d->last_status_ms=now;d->warning=(value&1U)!=0U;
        if((value&0x3EU)!=0U) { fail(d,ARCTON_E_IO); }
        else { d->ready=true;d->state=T_IDLE; }
        break;
    default:break;
    }
}
bool tmc2209_driver_ready(const tmc2209_driver_t *d,uint32_t now)
{ return d!=NULL && d->ready && d->error==ARCTON_OK && (uint32_t)(now-d->last_status_ms)<500U; }
