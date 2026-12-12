#include "config.h"
#include "bsp_api.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

/* Candidate flash layout: two independent 4 KiB erase sectors.
 * Confirm geometry in the selected flash driver before enabling persistence. */
#define MAGIC 0x41524354UL
#define SECTOR 4096U
#define RECORD_BYTES 64U
const parameter_t parameters[PARAM_COUNT]={
    {"TARGET SH K",10,300,10,ACCESS_INSTALLER},
    {"STARTUP SH K",10,300,10,ACCESS_INSTALLER},
    {"DEADBAND K",0,500,100,ACCESS_SERVICE},
    {"KP",1,30000,100,ACCESS_SERVICE},
    {"KI",0,30000,100,ACCESS_SERVICE},
    {"KD",0,30000,100,ACCESS_SERVICE},
    {"MAX STEPS PER UPDATE",1,30000,1,ACCESS_SERVICE},
    {"ANTI HUNT 0 OFF 1 ON",0,1,1,ACCESS_SERVICE},
    {"LOG PERIOD S",1,3600,1,ACCESS_INSTALLER},
    {"TEMP 0 C 1 F 2 K",0,2,1,ACCESS_INSTALLER},
    {"PRESSURE 0 BAR 1 PSI",0,1,1,ACCESS_INSTALLER}
};
#define COMMIT 0x434F4D54UL
static uint32_t crc32(const uint8_t *p, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFUL, i;
    while (n-- != 0U) {
        c ^= *p++;
        for (i = 0U; i < 8U; ++i) { c = (c >> 1U) ^ ((c & 1U) ? 0xEDB88320UL : 0U); }
    }
    return ~c;
}
static void put32(uint8_t *p, uint32_t v)
{
    unsigned i;
    for (i=0U; i<4U; ++i) { p[i]=(uint8_t)(v >> (8U*i)); }
}
static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8U) |
           ((uint32_t)p[2]<<16U) | ((uint32_t)p[3]<<24U);
}
static uint32_t config_crc(const arcton_config_t *c)
{
    uint8_t b[22+2*PARAM_COUNT]; uint32_t bits;
    memset(b, 0, sizeof(b));
    put32(b, c->magic); put32(b+4, c->schema);
    put32(b+8, c->refrigerant_id); put32(b+12, c->valve_id);
    memcpy(&bits, &c->target_superheat_k, sizeof(bits));
    put32(b+16, bits);
    b[20]=(uint8_t)c->overrides; b[21]=(uint8_t)(c->overrides>>8);
    for(unsigned i=0;i<PARAM_COUNT;i++) {
        b[22+i*2]=(uint8_t)c->values[i]; b[23+i*2]=(uint8_t)(c->values[i]>>8);
    }
    return crc32(b, sizeof(b));
}
void config_defaults(arcton_config_t *c)
{
    if (c == NULL) { return; }
    memset(c,0,sizeof(*c)); c->magic=MAGIC; c->schema=ARCTON_CONFIG_SCHEMA;
    c->target_superheat_k=6.0F; c->crc=config_crc(c);
}
bool config_is_valid(const arcton_config_t *c)
{
    if(!c || (c->overrides&~((1U<<PARAM_COUNT)-2U))) { return false; }
    for(unsigned i=1;i<PARAM_COUNT;i++) {
        if((c->overrides&(1U<<i)) && (c->values[i]<parameters[i].min ||
            c->values[i]>parameters[i].max)) { return false; }
    }
    return c->magic==MAGIC && c->schema==ARCTON_CONFIG_SCHEMA &&
           isfinite(c->target_superheat_k) && c->target_superheat_k>=1.0F &&
           c->target_superheat_k<=30.0F && c->crc==config_crc(c);
}
static bool decode_slot(const uint8_t *b, arcton_config_t *c, uint32_t *sequence)
{
    uint32_t bits;
    bool legacy=get32(b+4)==1U;
    unsigned end=legacy?24U:56U;
    if(get32(b+end+4)!=COMMIT || get32(b+end)!=crc32(b,end) || get32(b)!=MAGIC ||
       (!legacy && get32(b+4)!=ARCTON_CONFIG_SCHEMA) || get32(b+8)>65535U ||
       get32(b+12)>65535U) { return false; }
    config_defaults(c);
    c->refrigerant_id=(uint16_t)get32(b+8); c->valve_id=(uint16_t)get32(b+12);
    if(!legacy) {
        c->overrides=(uint16_t)get32(b+24);
        for(unsigned i=0;i<PARAM_COUNT;i++) {
            c->values[i]=(uint16_t)(b[28+2*i]|((uint16_t)b[29+2*i]<<8));
        }
    }
    bits=get32(b+16); memcpy(&c->target_superheat_k,&bits,sizeof(bits));
    *sequence=get32(b+20); c->crc=config_crc(c);
    return config_is_valid(c);
}
static bool read_slot(uint32_t address, arcton_config_t *c, uint32_t *sequence)
{
    uint8_t b[RECORD_BYTES];
    return bsp_flash_read(address,b,sizeof(b)) && decode_slot(b,c,sequence);
}
static bool newer(uint32_t a,uint32_t b)
{
    return a!=b && (uint32_t)(a-b)<0x80000000UL;
}
arcton_status_t config_load(arcton_config_t *c)
{
    arcton_config_t a,b; uint32_t sa=0U,sb=0U;
    bool va=read_slot(0U,&a,&sa), vb=read_slot(SECTOR,&b,&sb);
    if(c==NULL) { return ARCTON_E_INVALID; }
    if(!va && !vb) { return ARCTON_E_CRC; }
    *c=vb && (!va || newer(sb,sa)) ? b : a;
    return ARCTON_OK;
}
arcton_status_t config_save_atomic(const arcton_config_t *c)
{
    config_save_t save={0};
    arcton_status_t result=config_save_begin(&save,c);
    if(result!=ARCTON_OK) { return result; }
    while(save.pending) { config_save_process(&save); }
    return save.status;
}

arcton_status_t config_save_begin(config_save_t *s,const arcton_config_t *c)
{
    arcton_config_t normalized;
    if(s==NULL || c==NULL) { return ARCTON_E_INVALID; }
    if(s->pending) { return ARCTON_E_BUSY; }
    normalized=*c; normalized.crc=config_crc(&normalized);
    if(!config_is_valid(&normalized)) { return ARCTON_E_RANGE; }
    memset(s,0,sizeof(*s)); s->candidate=normalized;
    s->pending=true; s->status=ARCTON_E_BUSY;
    return ARCTON_OK;
}

void config_save_process(config_save_t *s)
{
    arcton_status_t result=ARCTON_OK;
    arcton_config_t a,b; uint32_t sa=0U,sb=0U,bits;
    bool va,vb;
    if(s==NULL || !s->pending) { return; }
    switch(s->phase) {
    case 0: case 1:
        result=bsp_flash_read_step((uint32_t)s->phase*SECTOR,s->slots[s->phase],64U);
        break;
    case 2:
        va=decode_slot(s->slots[0],&a,&sa); vb=decode_slot(s->slots[1],&b,&sb);
        if(vb && (!va || newer(sb,sa))) { s->address=0U; s->sequence=sb+1U; }
        else { s->address=SECTOR; s->sequence=va?sa+1U:1U; }
        put32(s->record,MAGIC); put32(s->record+4,ARCTON_CONFIG_SCHEMA);
        put32(s->record+8,s->candidate.refrigerant_id);
        put32(s->record+12,s->candidate.valve_id);
        memcpy(&bits,&s->candidate.target_superheat_k,4U); put32(s->record+16,bits);
        put32(s->record+20,s->sequence); put32(s->record+24,s->candidate.overrides);
        _Static_assert(PARAM_COUNT<=14,"Update schema before adding settings");
        for(unsigned i=0;i<PARAM_COUNT;i++) {
            s->record[28+2*i]=(uint8_t)s->candidate.values[i];
            s->record[29+2*i]=(uint8_t)(s->candidate.values[i]>>8);
        }
        put32(s->record+56,crc32(s->record,56U));
        put32(s->record+60,COMMIT);
        break;
    case 3: result=bsp_flash_erase_step(s->address,SECTOR); break;
    case 4: result=bsp_flash_write_step(s->address,s->record,60U); break;
    case 5:
        result=bsp_flash_read_step(s->address,s->verify,60U);
        if(result==ARCTON_OK && memcmp(s->record,s->verify,60U)!=0) { result=ARCTON_E_IO; }
        break;
    case 6: result=bsp_flash_write_step(s->address+60U,s->record+60U,4U); break;
    case 7:
        result=bsp_flash_read_step(s->address,s->verify,64U);
        if(result==ARCTON_OK && memcmp(s->record,s->verify,64U)!=0) { result=ARCTON_E_IO; }
        break;
    default: result=ARCTON_E_STATE; break;
    }
    if(result==ARCTON_E_BUSY) { return; }
    if(result!=ARCTON_OK || s->phase==7U) {
        s->pending=false; s->status=result;
    } else { ++s->phase; }
}
