#include "logging.h"
#include <string.h>
#define EVENT_DEPTH 32U
typedef struct { uint16_t type,length; uint32_t utc; uint8_t payload[40]; } queued_t;
static queued_t q[EVENT_DEPTH];
static unsigned head,tail,count;
static uint32_t dropped;
static bool inflight;
static flash_journal_t *storage;
static uint32_t (*clock_utc)(void);
void logging_init(void)
{
    memset(q,0,sizeof(q));head=0U;tail=0U;count=0U;dropped=0U;
    inflight=false;storage=NULL;clock_utc=NULL;
}
void logging_attach(flash_journal_t *j,uint32_t (*utc)(void))
{
    if(!inflight) { storage=j;clock_utc=utc; }
}
uint32_t logging_dropped(void) { return dropped; }
arcton_status_t logging_enqueue(uint16_t type,const void *payload,uint16_t length)
{
    if(length>40U || (payload==NULL && length!=0U)) { return ARCTON_E_INVALID; }
    if(count==EVENT_DEPTH) { if(dropped<UINT32_MAX) { ++dropped; } return ARCTON_E_BUSY; }
    q[head].type=type;q[head].length=length;
    q[head].utc=clock_utc!=NULL?clock_utc():0U;
    if(length!=0U) { memcpy(q[head].payload,payload,length); }
    head=(head+1U)%EVENT_DEPTH;++count;return ARCTON_OK;
}
void logging_event(fault_t f,uint16_t detail,uint32_t now)
{
    uint8_t p[8];unsigned i;
    for(i=0U;i<4U;++i) { p[i]=(uint8_t)(now>>(8U*i)); }
    p[4]=(uint8_t)f;p[5]=(uint8_t)((unsigned)f>>8U);
    p[6]=(uint8_t)detail;p[7]=(uint8_t)(detail>>8U);
    (void)logging_enqueue(1U,p,sizeof(p));
}
void logging_process(void)
{
    if(storage==NULL) { return; }
    flash_journal_process(storage);
    if(storage->error!=ARCTON_OK || !storage->ready) { return; }
    if(inflight) {
        if(storage->pending) { return; }
        tail=(tail+1U)%EVENT_DEPTH;--count;inflight=false;
    }
    if(count!=0U && !storage->pending &&
       flash_journal_append(storage,q[tail].type,q[tail].utc,q[tail].payload,
                            q[tail].length)==ARCTON_OK) { inflight=true; }
}
