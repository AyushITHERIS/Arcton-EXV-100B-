#include <assert.h>
#include <math.h>
#include <string.h>
#include "modbus_rtu.h"
#include "max31865_driver.h"
#include "hmi_view.h"
#include "flash_journal.h"
#include "logging.h"
#include "w25q128_driver.h"
#include "tmc2209_driver.h"
#include "register_map.h"
#include "pressure_conversion.h"
#include "test_assert.h"
static unsigned reads,writes;
static uint8_t read_words(void *ctx,bool inputs,uint16_t start,uint16_t count,uint16_t *out)
{
    unsigned i; (void)ctx; (void)inputs; ++reads;
    if((uint32_t)start+count>16U) { return 2U; }
    for(i=0U;i<count;++i) { out[i]=(uint16_t)(start+i); }
    return 0U;
}
static uint8_t write_words(void *ctx,uint16_t start,uint16_t count,const uint16_t *in)
{ (void)ctx;(void)start;(void)count;(void)in; ++writes; return 0U; }
static size_t seal(uint8_t *p,size_t n)
{ uint16_t c=modbus_crc16(p,n);p[n]=(uint8_t)c;p[n+1U]=(uint8_t)(c>>8U);return n+2U; }
static void test_modbus(void)
{
    modbus_server_t server={1U,NULL,read_words,write_words};
    uint8_t rx[256]={1,3,0,0,0,2},tx[256],out[256];
    modbus_receiver_t receiver; size_t n; unsigned i;
    assert(modbus_crc16((const uint8_t *)"123456789",9U)==0x4B37U);
    n=seal(rx,6U);
    assert(modbus_handle(&server,rx,n,tx,sizeof(tx))==9U && tx[2]==4U && tx[6]==1U);
    rx[7]^=1U; assert(modbus_handle(&server,rx,n,tx,sizeof(tx))==0U && reads==1U);
    rx[0]=0U; (void)seal(rx,6U);
    assert(modbus_handle(&server,rx,n,tx,sizeof(tx))==0U && reads==1U);
    rx[1]=6U; rx[5]=9U; (void)seal(rx,6U);
    assert(modbus_handle(&server,rx,n,tx,sizeof(tx))==0U && writes==1U);
    rx[0]=1U;rx[1]=16U;rx[4]=0U;rx[5]=2U;rx[6]=2U;
    n=seal(rx,9U); /* Bad byte count: must not mutate. */
    assert(modbus_handle(&server,rx,n,tx,sizeof(tx))==5U && tx[2]==3U && writes==1U);
    rx[1]=3U;rx[2]=255U;rx[3]=255U;rx[4]=0U;rx[5]=2U;n=seal(rx,6U);
    assert(modbus_handle(&server,rx,n,tx,sizeof(tx))==5U && tx[2]==2U && reads==1U);
    assert(modbus_receiver_init(&receiver,19200U,11U));
    for(i=0U;i<8U;++i) { modbus_receiver_push(&receiver,(uint8_t)i,i*570U); }
    assert(modbus_receiver_take(&receiver,8000U,out)==8U && out[7]==7U);
    modbus_receiver_push(&receiver,1U,9000U);
    modbus_receiver_push(&receiver,2U,10000U); /* illegal intra-frame gap */
    assert(modbus_receiver_take(&receiver,14000U,out)==0U);
    assert(modbus_receiver_init(&receiver,115200U,11U));
    for(i=0U;i<257U;++i) { modbus_receiver_push(&receiver,1U,i*100U); }
    assert(modbus_receiver_take(&receiver,30000U,out)==0U);
}
static uint8_t registers[8];
static bool bus_fault;
static arcton_status_t rtd_bus(void *ctx,const uint8_t *tx,uint8_t *rx,size_t n)
{
    unsigned address=tx[0]&0x7FU; size_t i; (void)ctx;
    if(bus_fault) { return ARCTON_E_IO; }
    assert(address+n-1U<=sizeof(registers));
    memset(rx,0,n);
    for(i=1U;i<n;++i) {
        if((tx[0]&0x80U)!=0U) {
            registers[address+i-1U]=tx[i];
            if(address+i-1U==0U) { registers[0]&=(uint8_t)~0x2EU; }
        } else { rx[i]=registers[address+i-1U]; }
    }
    return ARCTON_OK;
}
static void test_rtd(void)
{
    max31865_driver_t d;
    max31865_options_t o={rtd_bus,NULL,4000.0F,100U,30000U,11U,true};
    unsigned now;
    memset(registers,0,sizeof(registers)); registers[1]=0x40U;
    assert(max31865_init(&d,&o,0U)==ARCTON_OK);
    for(now=0U;now<200U;++now) { max31865_process(&d,now); }
    assert(d.sample.quality==QUALITY_VALID && fabsf(d.sample.value)<0.001F);
    bus_fault=true;
    for(now=200U;now<400U;++now) { max31865_process(&d,now); }
    assert(d.sample.quality==QUALITY_INVALID && d.error==ARCTON_E_IO);
    bus_fault=false;
}
static void test_view(void)
{
    hmi_view_t v; arcton_snapshot_t s={0};
    struct { uint16_t before,pixels[240],after; } row={.before=0x1234,.after=0x5678};
    unsigned y;
    hmi_build_view(&v,HMI_HOME,&s);
    assert(strstr(v.text[3],"--")!=NULL);
    for(y=0U;y<322U;++y) { hmi_view_scanline(&v,y,row.pixels); }
    assert(row.before==0x1234 && row.after==0x5678);
    s.measurement_valid=true;s.actual_superheat_k=6.25F;
    hmi_build_view(&v,HMI_HOME,&s);
    assert(strstr(v.text[3],"6.25")!=NULL);
    s.samples=2U; s.history[0]=INT16_MIN; s.history[1]=60;
    hmi_build_view(&v,HMI_TRENDS,&s);
    hmi_view_scanline(&v,220U,row.pixels);
    assert(row.pixels[232]==0x0841U && row.pixels[239]==0x07E0U);
}
static uint8_t journal_memory[8192];
static int journal_budget=-1;
static arcton_status_t journal_read(void *ctx,uint32_t a,void *data,uint32_t n)
{
    (void)ctx;assert(a>=8192U && a+n<=16384U);
    memcpy(data,journal_memory+(a-8192U),n);return ARCTON_OK;
}
static arcton_status_t journal_program(void *ctx,uint32_t a,const void *data,uint32_t n)
{
    const uint8_t *p=data;unsigned i;(void)ctx;assert(a>=8192U && a+n<=16384U);
    for(i=0U;i<n;++i){
        if(journal_budget==0){return ARCTON_E_IO;}
        if(journal_budget>0){--journal_budget;}
        journal_memory[a-8192U+i]&=p[i];
    }
    return ARCTON_OK;
}
static arcton_status_t journal_erase(void *ctx,uint32_t a,uint32_t n)
{
    (void)ctx;assert(a%4096U==0U && n==4096U && a>=8192U && a+n<=16384U);
    memset(journal_memory+(a-8192U),0xFF,n);return ARCTON_OK;
}
static void mount(flash_journal_t *j,const journal_storage_t *s)
{
    unsigned i;assert(flash_journal_init(j,s)==ARCTON_OK);
    assert(j->storage.size==8192U && j->storage.base==8192U && j->cursor==0U);
    assert(j->storage.read==journal_read);
    assert(j->storage.read(j->storage.context,8192U,j->scratch,64U)==ARCTON_OK);
    for(i=0U;i<128U;++i){flash_journal_process(j);}
    assert(j->ready && !j->pending);
}
static void drain(flash_journal_t *j)
{
    unsigned i;for(i=0U;i<256U && j->pending;++i){flash_journal_process(j);}
    assert(!j->pending);
}
static void test_journal(void)
{
    journal_storage_t storage={NULL,journal_read,journal_program,journal_erase,8192U,8192U};
    flash_journal_t j;uint8_t baseline[8192],payload[3]={1U,2U,3U};int cut;unsigned i;
    memset(journal_memory,0xFF,sizeof(journal_memory));mount(&j,&storage);
    assert(flash_journal_append(&j,1U,42U,payload,3U)==ARCTON_OK);drain(&j);
    assert(j.committed_sequence==1U && j.error==ARCTON_OK);
    memcpy(baseline,journal_memory,sizeof(baseline));
    for(cut=0;cut<64;++cut){
        memcpy(journal_memory,baseline,sizeof(baseline));mount(&j,&storage);
        journal_budget=cut;
        assert(flash_journal_append(&j,1U,43U,payload,3U)==ARCTON_OK);drain(&j);
        assert(j.error==ARCTON_E_IO);
        journal_budget=-1;mount(&j,&storage);
        assert(j.committed_sequence==1U);
        assert(flash_journal_append(&j,1U,44U,payload,3U)==ARCTON_OK);drain(&j);
        assert(j.committed_sequence==2U && j.error==ARCTON_OK);
    }
    for(i=0U;i<150U;++i){assert(flash_journal_append(&j,2U,i,payload,3U)==ARCTON_OK);drain(&j);}
    mount(&j,&storage);assert(j.committed_sequence==152U);
    logging_init();logging_attach(&j,NULL);
    for(i=0U;i<33U;++i){logging_event(FAULT_SENSOR,0U,i);}
    assert(logging_dropped()==1U);
    for(i=0U;i<400U;++i){logging_process();}
    assert(j.committed_sequence==184U);
}
static uint8_t nor_memory[4096],nor_status;
static uint32_t nor_now;
static uint32_t nor_time(void){return nor_now++;}
static arcton_status_t nor_bus(void *ctx,const uint8_t *tx,uint8_t *rx,size_t n)
{
    uint32_t a=0U;size_t i;(void)ctx;memset(rx,0,n);
    if(n>=4U){a=((uint32_t)tx[1]<<16U)|((uint32_t)tx[2]<<8U)|tx[3];}
    switch(tx[0]){
    case 0x9FU:rx[1]=0xEFU;rx[2]=0x40U;rx[3]=0x18U;break;
    case 5U:rx[1]=nor_status;break;
    case 6U:nor_status=2U;break;
    case 3U:assert(a+n-4U<=sizeof(nor_memory));memcpy(rx+4,nor_memory+a,n-4U);break;
    case 2U:
        assert(nor_status==2U && a+n-4U<=sizeof(nor_memory));
        for(i=4U;i<n;++i){nor_memory[a+i-4U]&=tx[i];}nor_status=0U;break;
    case 0x20U:assert(nor_status==2U && a==0U);memset(nor_memory,0xFF,4096U);nor_status=0U;break;
    default:assert(false);break;
    }
    return ARCTON_OK;
}
static void test_nor(void)
{
    w25q128_t d;arcton_status_t result;uint8_t p[4]={1,2,3,4},out[4];unsigned i;
    assert(w25q128_init(&d,NULL,nor_bus,nor_time)==ARCTON_OK);
    result=ARCTON_E_BUSY;
    for(i=0U;i<100U && result==ARCTON_E_BUSY;++i){result=w25q128_erase(&d,0U,4096U);}
    assert(result==ARCTON_OK);
    result=ARCTON_E_BUSY;
    for(i=0U;i<100U && result==ARCTON_E_BUSY;++i){result=w25q128_program(&d,8U,p,4U);}
    assert(result==ARCTON_OK);
    result=ARCTON_E_BUSY;
    for(i=0U;i<100U && result==ARCTON_E_BUSY;++i){result=w25q128_read(&d,8U,out,4U);}
    assert(result==ARCTON_OK && memcmp(p,out,4U)==0);
    assert(w25q128_program(&d,255U,p,4U)==ARCTON_E_INVALID);
    assert(w25q128_read(&d,0xFFFFFFU,out,4U)==ARCTON_E_INVALID);
}
static uint32_t tmc_registers[128];
static uint8_t tmc_counter;
static bool tmc_ignore_write,tmc_stall;
static arcton_status_t tmc_bus(void *ctx,const uint8_t *tx,uint16_t n,uint8_t *rx,uint16_t rn)
{
    uint8_t reg=tx[2]&0x7FU;uint32_t value;(void)ctx;
    if(tmc_stall) { return ARCTON_E_BUSY; }
    assert(tmc2209_crc(tx,n-1U)==tx[n-1U]);
    if(n==8U) {
        assert(rn==0U);
        if(!tmc_ignore_write) {
            value=((uint32_t)tx[3]<<24U)|((uint32_t)tx[4]<<16U)|((uint32_t)tx[5]<<8U)|tx[6];
            if(reg==1U) { tmc_registers[reg]&=~value; }
            else { tmc_registers[reg]=value; }
            ++tmc_counter;
        }
    } else {
        assert(n==4U && rn==8U);
        value=reg==2U?tmc_counter:tmc_registers[reg];
        rx[0]=5U;rx[1]=0xFFU;rx[2]=reg;
        rx[3]=(uint8_t)(value>>24U);rx[4]=(uint8_t)(value>>16U);
        rx[5]=(uint8_t)(value>>8U);rx[6]=(uint8_t)value;rx[7]=tmc2209_crc(rx,7U);
    }
    return ARCTON_OK;
}
static void test_tmc_driver(void)
{
    tmc2209_driver_t d;
    const tmc_setting_t plan[]={{0U,0xC0U,0xC3U},{0x10U,0x1000U,0U},{0x6CU,0x10000053UL,0xFFFFFFFFUL}};
    unsigned now;
    memset(tmc_registers,0,sizeof(tmc_registers));tmc_registers[6]=0x21000000UL;
    tmc_counter=254U;
    assert(tmc2209_driver_init(&d,NULL,tmc_bus,0U,plan,3U,0U)==ARCTON_OK);
    for(now=0U;now<300U;now+=10U) { tmc2209_driver_process(&d,now); }
    assert(tmc2209_driver_ready(&d,300U));
    tmc_registers[0x6F]=2U;
    for(now=300U;now<500U;now+=10U) { tmc2209_driver_process(&d,now); }
    assert(!tmc2209_driver_ready(&d,500U) && d.error==ARCTON_E_IO);
    tmc_registers[0x6F]=0U;tmc_ignore_write=true;
    assert(tmc2209_driver_init(&d,NULL,tmc_bus,0U,plan,3U,0U)==ARCTON_OK);
    for(now=0U;now<300U;now+=10U) { tmc2209_driver_process(&d,now); }
    assert(!d.ready && d.error==ARCTON_E_IO);
    tmc_ignore_write=false;tmc_stall=true;
    assert(tmc2209_driver_init(&d,NULL,tmc_bus,0U,plan,3U,0U)==ARCTON_OK);
    for(now=0U;now<300U;now+=10U) { tmc2209_driver_process(&d,now); }
    assert(d.error==ARCTON_E_IO);tmc_stall=false;
}
static void test_registers(void)
{
    arcton_snapshot_t s={.measurement_valid=true,.actual_superheat_k=6.25F};
    uint16_t words[16];
    assert(arcton_register_read(&s,true,0U,16U,words)==0U);
    assert(words[8]==625U && words[5]==0x8000U && words[11]==0xFFFFU);
    assert(arcton_register_read(&s,true,15U,2U,words)==2U);
    assert(arcton_register_read(&s,false,0U,1U,words)==2U);
    s.settings[PARAM_KP]=231;
    assert(!arcton_register_read(&s,false,100,PARAM_COUNT,words) && words[PARAM_KP]==231);
    assert(arcton_register_read(&s,false,110,2,words)==2);
}
void test_services(void)
{
    puts("modbus tests");fflush(stdout);test_modbus();
    puts("rtd tests");fflush(stdout);test_rtd();
    puts("view tests");fflush(stdout);test_view();
    puts("journal tests");fflush(stdout);test_journal();
    puts("nor tests");fflush(stdout);test_nor();
    puts("tmc driver tests");fflush(stdout);test_tmc_driver();test_registers();
    {
        pressure_calibration_t c={0.0F,16.0F,0.1F,0.9F,2.0F,0.04F,0.99F,TRANSDUCER_ABSOLUTE};
        float p;
        assert(pressure_from_adc(&c,1250U,4095U,4.095F,5.0F,0.0F,&p)==ARCTON_OK);
        assert(fabsf(p-8.0F)<0.001F);
        c.reference=TRANSDUCER_GAUGE;
        assert(pressure_from_adc(&c,1250U,4095U,4.095F,5.0F,1.0F,&p)==ARCTON_OK);
        assert(fabsf(p-9.0F)<0.001F);
        assert(pressure_from_adc(&c,4095U,4095U,4.095F,5.0F,1.0F,&p)==ARCTON_E_RANGE);
        assert(pressure_from_adc(&c,1250U,4095U,4.095F,0.0F,1.0F,&p)==ARCTON_E_INVALID);
    }
}
