#include "modbus_rtu.h"
#include <string.h>
uint16_t modbus_crc16(const uint8_t *p,size_t n)
{
    uint16_t c=0xFFFFU; size_t i;
    if(p==NULL) { return c; }
    for(i=0U;i<n;++i) {
        unsigned bit; c^=p[i];
        for(bit=0U;bit<8U;++bit) { c=(uint16_t)((c>>1U)^((c&1U)?0xA001U:0U)); }
    }
    return c;
}
static uint16_t be16(const uint8_t *p) { return (uint16_t)((uint16_t)p[0]<<8U)|p[1]; }
static void put16(uint8_t *p,uint16_t v) { p[0]=(uint8_t)(v>>8U); p[1]=(uint8_t)v; }
static size_t finish(uint8_t *p,size_t n)
{
    uint16_t c=modbus_crc16(p,n); p[n]=(uint8_t)c; p[n+1U]=(uint8_t)(c>>8U);
    return n+2U;
}
size_t modbus_handle(const modbus_server_t *s,const uint8_t *rx,size_t n,
                     uint8_t *tx,size_t capacity)
{
    uint16_t words[125],start=0U,count=0U,crc;
    uint8_t function,error=0U; size_t length=0U; unsigned i; bool broadcast;
    if(s==NULL || rx==NULL || tx==NULL || capacity<256U || n<4U || n>256U ||
       s->address<1U || s->address>247U) { return 0U; }
    if(rx[0]!=s->address && rx[0]!=0U) { return 0U; }
    crc=modbus_crc16(rx,n-2U);
    if(rx[n-2U]!=(uint8_t)crc || rx[n-1U]!=(uint8_t)(crc>>8U)) { return 0U; }
    function=rx[1]; broadcast=rx[0]==0U;
    tx[0]=s->address; tx[1]=function;
    if(function==3U || function==4U) {
        if(broadcast) { return 0U; }
        if(n!=8U) { error=3U; }
        else {
            start=be16(rx+2); count=be16(rx+4);
            if(count==0U || count>125U) { error=3U; }
            else if((uint32_t)start+count>65536UL) { error=2U; }
            else if(s->read==NULL) { error=1U; }
            else {
                error=s->read(s->context,function==4U,start,count,words);
                if(error==0U) {
                    tx[2]=(uint8_t)(count*2U);
                    for(i=0U;i<count;++i) { put16(tx+3U+2U*i,words[i]); }
                    length=3U+2U*count;
                }
            }
        }
    } else if(function==6U || function==16U) {
        if((function==6U && n!=8U) || (function==16U && n<11U)) { error=3U; }
        else {
            start=be16(rx+2); count=function==6U ? 1U : be16(rx+4);
            if(count==0U || count>123U ||
               (function==16U && (rx[6]!=(uint8_t)(count*2U) || n!=9U+2U*count))) {
                error=3U;
            } else if((uint32_t)start+count>65536UL) { error=2U; }
            else if(s->write==NULL) { error=1U; }
            else {
                for(i=0U;i<count;++i) { words[i]=be16(rx+(function==6U?4U:7U)+2U*i); }
                error=s->write(s->context,start,count,words);
                if(error==0U) {
                    memcpy(tx+2,rx+2,4U); length=6U;
                }
            }
        }
    } else { error=1U; }
    if(broadcast) { return 0U; }
    if(error!=0U) {
        tx[1]=(uint8_t)(function|0x80U);
        tx[2]=(error<=4U || error==6U) ? error : 4U;
        length=3U;
    }
    return finish(tx,length);
}
bool modbus_receiver_init(modbus_receiver_t *r,uint32_t baud,uint8_t bits)
{
    if(r==NULL || baud<1200U || baud>115200U || bits<10U || bits>12U) { return false; }
    memset(r,0,sizeof(*r));
    r->t15_us=baud>19200U ? 750U : ((uint32_t)bits*1500000U+baud-1U)/baud;
    r->t35_us=baud>19200U ? 1750U : ((uint32_t)bits*3500000U+baud-1U)/baud;
    return true;
}
void modbus_receiver_push(modbus_receiver_t *r,uint8_t byte,uint32_t now)
{
    uint32_t gap;
    if(r==NULL || r->t35_us==0U) { return; }
    gap=now-r->last_us;
    if(r->receiving && gap>=r->t35_us) {
        /* Previous untaken frame is dropped, never merged with a new frame. */
        r->receiving=false; r->size=0U; r->invalid=false;
    } else if(r->receiving && gap>r->t15_us) { r->invalid=true; }
    r->receiving=true; r->last_us=now;
    if(r->size>=sizeof(r->bytes)) { r->invalid=true; }
    else if(!r->invalid) { r->bytes[r->size++]=byte; }
}
size_t modbus_receiver_take(modbus_receiver_t *r,uint32_t now,uint8_t out[256])
{
    size_t n;
    if(r==NULL || out==NULL || !r->receiving || (uint32_t)(now-r->last_us)<r->t35_us) { return 0U; }
    n=r->invalid ? 0U : r->size;
    memcpy(out,r->bytes,n);
    r->receiving=false; r->size=0U; r->invalid=false;
    return n;
}
