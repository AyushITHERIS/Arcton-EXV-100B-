#include "w25q128_driver.h"
#include <string.h>
enum { NOR_IDLE,NOR_IDENTIFY,NOR_READY,NOR_WREN,NOR_WEL,NOR_COMMAND,
       NOR_POLL,NOR_VERIFY,NOR_FAILED };
enum { NOR_READ=1,NOR_PROGRAM,NOR_ERASE };
arcton_status_t w25q128_init(w25q128_t *d,void *ctx,nor_spi_fn spi,uint32_t (*time)(void))
{
    if(d==NULL || spi==NULL || time==NULL) { return ARCTON_E_INVALID; }
    memset(d,0,sizeof(*d));d->context=ctx;d->transfer=spi;d->time_ms=time;return ARCTON_OK;
}
static arcton_status_t operation(w25q128_t *d,uint8_t op,uint32_t address,
                                 void *out,const void *in,uint32_t length)
{
    uint8_t tx[260]={0},rx[260]={0};size_t n=0U;
    arcton_status_t status;uint32_t a;unsigned i;
    if(d==NULL || d->transfer==NULL || d->time_ms==NULL || length==0U ||
       address>=0x1000000UL || length>0x1000000UL-address ||
       (op==NOR_READ && (out==NULL || length>256U)) ||
       (op==NOR_PROGRAM && (in==NULL || length>256U || address%256U+length>256U)) ||
       (op==NOR_ERASE && (length!=4096U || address%4096U!=0U))) { return ARCTON_E_INVALID; }
    if(d->state==NOR_FAILED) { return ARCTON_E_IO; }
    if(d->state==NOR_IDLE) {
        d->operation=op;d->address=address;d->length=length;d->verify_offset=0U;
        if(op==NOR_PROGRAM) { memcpy(d->expected,in,length); }
        d->started_ms=d->time_ms();d->state=d->identified?NOR_READY:NOR_IDENTIFY;
    } else if(op!=d->operation || address!=d->address || length!=d->length ||
              (op==NOR_PROGRAM && memcmp(in,d->expected,length)!=0)) { return ARCTON_E_BUSY; }
    if((uint32_t)(d->time_ms()-d->started_ms)>3000U) {
        d->state=NOR_FAILED;return ARCTON_E_IO;
    }
    a=address+d->verify_offset;
    switch(d->state) {
    case NOR_IDENTIFY:tx[0]=0x9FU;n=4U;break;
    case NOR_READY:case NOR_WEL:case NOR_POLL:tx[0]=5U;n=2U;break;
    case NOR_WREN:tx[0]=6U;n=1U;break;
    case NOR_COMMAND:
        tx[0]=op==NOR_READ?3U:(op==NOR_PROGRAM?2U:0x20U);
        tx[1]=(uint8_t)(address>>16U);tx[2]=(uint8_t)(address>>8U);tx[3]=(uint8_t)address;
        n=op==NOR_ERASE?4U:4U+length;
        if(op==NOR_PROGRAM) { memcpy(tx+4,d->expected,length); } break;
    case NOR_VERIFY:
        tx[0]=3U;tx[1]=(uint8_t)(a>>16U);tx[2]=(uint8_t)(a>>8U);tx[3]=(uint8_t)a;
        n=4U+(op==NOR_ERASE?256U:length);break;
    default:return ARCTON_E_STATE;
    }
    status=d->transfer(d->context,tx,rx,n);
    if(status==ARCTON_E_BUSY) { return status; }
    if(status!=ARCTON_OK) { d->state=NOR_FAILED;return status; }
    switch(d->state) {
    case NOR_IDENTIFY:
        if(rx[1]!=0xEFU || rx[2]!=0x40U || rx[3]!=0x18U) {
            d->state=NOR_FAILED;return ARCTON_E_IO;
        }
        d->identified=true;d->state=NOR_READY;break;
    case NOR_READY:
        if((rx[1]&1U)==0U) { d->state=op==NOR_READ?NOR_COMMAND:NOR_WREN; }
        break;
    case NOR_WREN:d->state=NOR_WEL;break;
    case NOR_WEL:
        if((rx[1]&3U)!=2U) { d->state=NOR_FAILED;return ARCTON_E_IO; }
        d->state=NOR_COMMAND;break;
    case NOR_COMMAND:
        if(op==NOR_READ) { memcpy(out,rx+4,length);d->state=NOR_IDLE;return ARCTON_OK; }
        d->state=NOR_POLL;break;
    case NOR_POLL:if((rx[1]&1U)==0U) { d->state=NOR_VERIFY; }break;
    case NOR_VERIFY:
        if(op==NOR_PROGRAM) {
            if(memcmp(rx+4,d->expected,length)!=0) { d->state=NOR_FAILED;return ARCTON_E_IO; }
        } else {
            for(i=4U;i<260U;++i) {
                if(rx[i]!=0xFFU) { d->state=NOR_FAILED;return ARCTON_E_IO; }
            }
            d->verify_offset+=256U;
            if(d->verify_offset<length) { return ARCTON_E_BUSY; }
        }
        d->state=NOR_IDLE;return ARCTON_OK;
    default:break;
    }
    return ARCTON_E_BUSY;
}
arcton_status_t w25q128_read(void *d,uint32_t a,void *out,uint32_t n)
{ return operation(d,NOR_READ,a,out,NULL,n); }
arcton_status_t w25q128_program(void *d,uint32_t a,const void *in,uint32_t n)
{ return operation(d,NOR_PROGRAM,a,NULL,in,n); }
arcton_status_t w25q128_erase(void *d,uint32_t a,uint32_t n)
{ return operation(d,NOR_ERASE,a,NULL,NULL,n); }
