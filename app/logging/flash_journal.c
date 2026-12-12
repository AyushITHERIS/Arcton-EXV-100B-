#include "flash_journal.h"
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
enum { J_SCAN,J_IDLE,J_PREPARE,J_ERASE,J_BODY,J_VERIFY,J_COMMIT,J_FINAL,J_FAILED };
#define J_MAGIC 0x314A5845UL
#define J_COMMIT_MARKER 0xA65C39E1UL
static void put32(uint8_t *p,uint32_t v)
{ unsigned i;for(i=0;i<4U;++i){p[i]=(uint8_t)(v>>(8U*i));} }
static uint32_t get32(const uint8_t *p)
{ return (uint32_t)p[0]|((uint32_t)p[1]<<8U)|((uint32_t)p[2]<<16U)|((uint32_t)p[3]<<24U); }
static uint32_t crc(const uint8_t *p,unsigned n)
{
    uint32_t c=0xFFFFFFFFUL;unsigned i,b;
    for(i=0;i<n;++i){c^=p[i];for(b=0;b<8U;++b){c=(c>>1U)^((c&1U)?0xEDB88320UL:0U);}}
    return ~c;
}
bool flash_journal_record_valid(const uint8_t r[64])
{
    return r!=NULL && get32(r)==J_MAGIC && get32(r+60)==J_COMMIT_MARKER &&
           r[11]==0U && r[10]<=40U && get32(r+56)==crc(r,56U);
}
static bool newer(uint32_t a,uint32_t b)
{ return a!=b && (uint32_t)(a-b)<0x80000000UL; }
arcton_status_t journal_csv(const uint8_t r[64],char *out,uint32_t capacity)
{
    if(!out || !capacity || !flash_journal_record_valid(r)) { return ARCTON_E_INVALID; }
    unsigned type=r[8]+256U*r[9];
    const uint8_t *p=r+16;
    int n;
    if(type==1 && r[10]==8) {
        n=snprintf(out,capacity,"%lu,%lu,%lu,event,%u,%u,,,,,,,,,",
            (unsigned long)get32(r+4),(unsigned long)get32(r+12),(unsigned long)get32(p),
            p[4]+256U*p[5],p[6]+256U*p[7]);
    } else if(type==2 && r[10]==34) {
        char fields[6][24]={{0}};
        for(unsigned i=0;i<5;i++) {
            if(i!=4 && !(p[33]&1U)) { continue; }
            float x;
            memcpy(&x,p+4+4*i,4);
            if(!isfinite(x) || fabsf(x)>99999) { return ARCTON_E_RANGE; }
            long v=lroundf(fabsf(x)*1000);
            (void)snprintf(fields[i],24,"%s%ld.%03ld",x<0?"-":"",v/1000,v%1000);
        }
        if(p[33]&2U) { (void)snprintf(fields[5],24,"%lu",(unsigned long)get32(p+24)); }
        n=snprintf(out,capacity,"%lu,%lu,%lu,trend,,,%s,%s,%s,%s,%s,%s,%lu,%u,%u",
            (unsigned long)get32(r+4),(unsigned long)get32(r+12),(unsigned long)get32(p),
            fields[0],fields[1],fields[2],fields[3],fields[4],fields[5],
            (unsigned long)get32(p+28),(unsigned)p[32],(unsigned)((p[33]>>2)&1U));
    } else { return ARCTON_E_INVALID; }
    return n>=0 && (uint32_t)n<capacity?ARCTON_OK:ARCTON_E_RANGE;
}
static bool blank(const uint8_t *p)
{ unsigned i;for(i=0;i<64U;++i){if(p[i]!=0xFFU){return false;}}return true; }
static bool completed(flash_journal_t *j,arcton_status_t s)
{
    if(s==ARCTON_E_BUSY){return false;}
    if(s!=ARCTON_OK){j->error=s;j->state=J_FAILED;j->ready=false;j->pending=false;return false;}
    return true;
}
arcton_status_t flash_journal_init(flash_journal_t *j,const journal_storage_t *s)
{
    if(j==NULL || s==NULL || s->read==NULL || s->program==NULL || s->erase==NULL ||
       s->base<8192U || s->base%4096U!=0U || s->size<8192U || s->size%4096U!=0U ||
       s->base>0x1000000UL || s->size>0x1000000UL-s->base) {return ARCTON_E_INVALID;}
    memset(j,0,sizeof(*j));j->storage=*s;return ARCTON_OK;
}
arcton_status_t flash_journal_append(flash_journal_t *j,uint16_t type,uint32_t time,
                                    const void *payload,uint16_t length)
{
    if(j==NULL || length>40U || (payload==NULL && length!=0U)){return ARCTON_E_INVALID;}
    if(!j->ready || j->pending || j->state!=J_IDLE){return ARCTON_E_BUSY;}
    memset(j->record,0xFF,64U);put32(j->record,J_MAGIC);
    put32(j->record+4,j->found?j->newest_sequence+1U:1U);
    j->record[8]=(uint8_t)type;j->record[9]=(uint8_t)(type>>8U);
    j->record[10]=(uint8_t)length;j->record[11]=0U;
    put32(j->record+12,time);
    if(length!=0U){memcpy(j->record+16,payload,length);}
    put32(j->record+56,crc(j->record,56U));put32(j->record+60,J_COMMIT_MARKER);
    j->pending=true;j->state=J_PREPARE;return ARCTON_OK;
}
void flash_journal_process(flash_journal_t *j)
{
    uint32_t count,address,seq;arcton_status_t result;
    if(j==NULL || j->storage.read==NULL){return;}
    count=j->storage.size/64U;address=j->storage.base+j->next*64U;
    switch(j->state){
    case J_SCAN:
        result=j->storage.read(j->storage.context,j->storage.base+j->cursor*64U,j->scratch,64U);
        if(!completed(j,result)){return;}
        if(flash_journal_record_valid(j->scratch)){
            seq=get32(j->scratch+4);
            if(!j->found || newer(seq,j->newest_sequence)){
                j->found=true;j->newest_sequence=seq;j->newest_index=j->cursor;
            }
        }
        if(++j->cursor==count){
            j->next=j->found?(j->newest_index+1U)%count:0U;
            j->committed_sequence=j->newest_sequence;j->ready=true;j->state=J_IDLE;
        }
        break;
    case J_PREPARE:
        if(j->next%64U==0U){j->state=J_ERASE;break;}
        result=j->storage.read(j->storage.context,address,j->scratch,64U);
        if(!completed(j,result)){return;}
        if(blank(j->scratch)){j->state=J_BODY;}
        else{j->next=(j->next+1U)%count;} /* Skip torn/occupied slots to next erase boundary. */
        break;
    case J_ERASE:
        result=j->storage.erase(j->storage.context,address,4096U);
        if(completed(j,result)){j->state=J_BODY;}
        break;
    case J_BODY:
        result=j->storage.program(j->storage.context,address,j->record,60U);
        if(completed(j,result)){j->state=J_VERIFY;}
        break;
    case J_VERIFY:
        result=j->storage.read(j->storage.context,address,j->scratch,64U);
        if(!completed(j,result)){return;}
        if(memcmp(j->scratch,j->record,60U)!=0 || get32(j->scratch+60)!=0xFFFFFFFFUL){
            (void)completed(j,ARCTON_E_IO);return;
        }
        j->state=J_COMMIT;break;
    case J_COMMIT:
        result=j->storage.program(j->storage.context,address+60U,j->record+60U,4U);
        if(completed(j,result)){j->state=J_FINAL;}
        break;
    case J_FINAL:
        result=j->storage.read(j->storage.context,address,j->scratch,64U);
        if(!completed(j,result)){return;}
        if(memcmp(j->scratch,j->record,64U)!=0 || !flash_journal_record_valid(j->scratch)){
            (void)completed(j,ARCTON_E_IO);return;
        }
        j->found=true;j->newest_index=j->next;
        j->newest_sequence=get32(j->record+4);j->committed_sequence=j->newest_sequence;
        j->next=(j->next+1U)%count;j->pending=false;j->state=J_IDLE;break;
    default:break;
    }
}
