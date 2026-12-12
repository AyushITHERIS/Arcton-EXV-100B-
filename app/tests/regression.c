/* Standalone regression image: simulated BSP, no motor/peripheral access.
 * Never link this file into the production application. */
#include <assert.h>
#include <math.h>
#include <string.h>
#include "superheat.h"
#include "exv_motion.h"
#include "config.h"
#include "controller_sequence.h"
#include "threshold_protection.h"
#include "hmi.h"
#include "sensor_service.h"
#include "tmc2209_protocol.h"
#include "rtd_conversion.h"
#include "app.h"
#include "test_assert.h"
#include "flash_journal.h"
#include "register_map.h"

static uint32_t clock_ms;
static bool busy, completed;
static uint8_t flash_memory[16384];
static int32_t write_budget=-1;
static unsigned storage_busy,storage_calls;
static float sample_value=4.0F;
static uint32_t sample_ms;
static bool sample_ok=true;
bool bsp_sensor_is_present(bsp_sensor_id_t id)
{ return id==BSP_SENSOR_SUCTION_PRESSURE || id==BSP_SENSOR_SUCTION_RTD; }
bool bsp_sensor_sample(bsp_sensor_id_t id,float *value,uint32_t *acquired)
{
    *value=id==BSP_SENSOR_SUCTION_RTD ? 10.0F : sample_value;
    *acquired=sample_ms; return sample_ok;
}
static unsigned watchdog_kicks;
static bool backup_output;
void bsp_do_set(bsp_do_id_t output,bool value)
{ if(output==BSP_DO_BACKUP_TRIGGER) { backup_output=value; } }
void bsp_watchdog_kick(void) { ++watchdog_kicks; }
uint32_t bsp_time_ms(void) { return clock_ms; }
void bsp_exv_set_enable(bool enable) { (void)enable; }
void bsp_exv_set_direction(bool opening) { (void)opening; }
bool bsp_exv_step_start(uint32_t pulses,uint32_t rate)
{
    assert(pulses>0U && rate>0U);
    busy=true; completed=false; return true;
}
bool bsp_exv_is_busy(void) { return busy; }
bool bsp_exv_completed_successfully(void) { return completed; }
void bsp_exv_abort(void) { busy=false; completed=false; }
uint8_t bsp_hmi_buttons_read(void) { return 0U; }
bool bsp_flash_read(uint32_t address,void *data,uint32_t length)
{
    if(address>sizeof(flash_memory) || length>sizeof(flash_memory)-address) { return false; }
    memcpy(data,flash_memory+address,length); return true;
}
bool bsp_flash_erase(uint32_t address,uint32_t length)
{
    if(address%4096U!=0U || length!=4096U || address>sizeof(flash_memory)-length) { return false; }
    memset(flash_memory+address,0xFF,length); return true;
}
bool bsp_flash_write(uint32_t address,const void *data,uint32_t length)
{
    const uint8_t *p=data; uint32_t i;
    if(address>sizeof(flash_memory) || length>sizeof(flash_memory)-address) { return false; }
    for(i=0U;i<length;++i) {
        if(write_budget==0) { return false; }
        if(write_budget>0) { --write_budget; }
        flash_memory[address+i]&=p[i];
    }
    return true;
}
arcton_status_t bsp_flash_read_step(uint32_t a,void *p,uint32_t n)
{
    ++storage_calls;
    if(storage_busy) { --storage_busy; return ARCTON_E_BUSY; }
    return bsp_flash_read(a,p,n)?ARCTON_OK:ARCTON_E_IO;
}
arcton_status_t bsp_flash_write_step(uint32_t a,const void *p,uint32_t n)
{
    ++storage_calls;
    if(storage_busy) { --storage_busy; return ARCTON_E_BUSY; }
    return bsp_flash_write(a,p,n)?ARCTON_OK:ARCTON_E_IO;
}
arcton_status_t bsp_flash_erase_step(uint32_t a,uint32_t n)
{
    ++storage_calls;
    if(storage_busy) { --storage_busy; return ARCTON_E_BUSY; }
    return bsp_flash_erase(a,n)?ARCTON_OK:ARCTON_E_IO;
}
static void test_pid(void)
{
    superheat_controller_t c; float sh;
    sh_tuning_t t={2.0F,0.1F,0.0F,0.1F,-30.0F,30.0F,20.0F};
    superheat_controller_init(&c,&t);
    assert(superheat_controller_update(&c,10.0F,6.0F,0.5F)>0);
    superheat_controller_init(&c,&t);
    assert(superheat_controller_update(&c,2.0F,6.0F,0.5F)<0);
    assert(superheat_controller_update(&c,NAN,6.0F,0.5F)==0);
    assert(superheat_calculate(NAN,0.0F,&sh)==ARCTON_E_INVALID);
    assert(superheat_calculate(2.1F,-4.1F,&sh)==ARCTON_OK);
    assert(fabsf(sh-6.2F)<0.001F);
    superheat_controller_init(&c,&t);
    (void)superheat_controller_update(&c,100.0F,6.0F,0.5F);
    assert(c.integral==0.0F);
}
static void test_motion(void)
{
    valve_profile_t v={.total_steps=1600U,.max_steps=1600U,.min_steps=100U,
        .max_step_rate_hz=200U,.run_current_a=0.5F,.hold_current_a=0.1F,
        .home_max_steps=1800U,.opening_is_positive=true};
    exv_motion_t m;
    exv_motion_init(&m,&v);
    assert(exv_motion_move_to(&m,500)==ARCTON_E_STATE);
    assert(exv_motion_home(&m)==ARCTON_OK);
    busy=false; completed=false; exv_motion_update(&m);
    assert(!m.referenced && m.state==EXV_FAULT);
    assert(exv_motion_home(&m)==ARCTON_OK);
    busy=false; completed=true; exv_motion_update(&m);
    assert(m.referenced && m.position_steps==0);
    assert(exv_motion_move_to(&m,500)==ARCTON_OK);
    assert(m.position_steps==0);
    busy=false; completed=true; exv_motion_update(&m);
    assert(m.position_steps==500);
    assert(exv_motion_move_to(&m,1700)==ARCTON_E_RANGE);
    assert(exv_motion_move_to(&m,600)==ARCTON_OK);
    clock_ms+=10000U; exv_motion_update(&m);
    assert(m.state==EXV_FAULT && !m.referenced);
}
static void test_atomic_save(void)
{
    arcton_config_t a,b,c; uint8_t baseline[8192]; int i;
    memset(flash_memory,0xFF,sizeof(flash_memory));
    config_defaults(&a); assert(config_save_atomic(&a)==ARCTON_OK);
    memcpy(baseline,flash_memory,sizeof(baseline));
    b=a; b.target_superheat_k=8.0F;
    /* Cut the program operation at each byte, including commit marker bytes. */
    for(i=0;i<64;++i) {
        memcpy(flash_memory,baseline,sizeof(baseline)); write_budget=i;
        assert(config_save_atomic(&b)==ARCTON_E_IO);
        assert(config_load(&c)==ARCTON_OK && c.target_superheat_k==6.0F);
    }
    write_budget=-1;
    assert(config_save_atomic(&b)==ARCTON_OK);
    assert(config_load(&c)==ARCTON_OK && c.target_superheat_k==8.0F);
}
static void test_async_save(void)
{
    arcton_config_t a,b,loaded;
    config_save_t save={0};
    uint8_t baseline[8192]; unsigned n,phase,calls; int cut;
    memset(flash_memory,0xFF,sizeof(flash_memory)); write_budget=-1;
    config_defaults(&a); assert(config_save_atomic(&a)==ARCTON_OK);
    memcpy(baseline,flash_memory,sizeof(baseline)); b=a; b.target_superheat_k=8.0F;
    /* Reboot after each state: only a complete old/new record is visible. */
    for(phase=0U;phase<=8U;++phase) {
        memcpy(flash_memory,baseline,sizeof(baseline)); memset(&save,0,sizeof(save));
        assert(config_save_begin(&save,&b)==ARCTON_OK);
        assert(config_save_begin(&save,&a)==ARCTON_E_BUSY);
        for(n=0U;n<phase;++n) {
            calls=storage_calls; config_save_process(&save);
            assert(storage_calls-calls<=1U);
        }
        assert(config_load(&loaded)==ARCTON_OK);
        assert(loaded.target_superheat_k==(phase>=7U?8.0F:6.0F));
    }
    /* Pending erase yields repeatedly without changing phase or old data. */
    memcpy(flash_memory,baseline,sizeof(baseline)); memset(&save,0,sizeof(save));
    assert(config_save_begin(&save,&b)==ARCTON_OK);
    for(n=0U;n<3U;++n) { config_save_process(&save); }
    storage_busy=1000U;
    for(n=0U;n<1000U;++n) {
        calls=storage_calls; config_save_process(&save);
        assert(save.pending && save.phase==3U && storage_calls==calls+1U);
    }
    while(save.pending) { config_save_process(&save); }
    assert(save.status==ARCTON_OK && config_is_valid(&save.candidate));
    /* Power loss in every byte of body or commit preserves the prior slot. */
    for(cut=0;cut<64;++cut) {
        memcpy(flash_memory,baseline,sizeof(baseline)); memset(&save,0,sizeof(save));
        write_budget=cut; assert(config_save_begin(&save,&b)==ARCTON_OK);
        for(n=0U;n<10U && save.pending;++n) { config_save_process(&save); }
        assert(!save.pending && save.status==ARCTON_E_IO);
        assert(config_load(&loaded)==ARCTON_OK && loaded.target_superheat_k==6.0F);
    }
    write_budget=-1; b.target_superheat_k=NAN;
    assert(config_save_begin(&save,&b)==ARCTON_E_RANGE);
}
static void test_protection(void)
{
    protection_channel_t c={0};
    protection_rule_t r={.enabled=true,.latching=true,.direction=LIMIT_LOW,
        .threshold=2.0F,.hysteresis=0.5F,.entry_delay_ms=100U,.recovery_delay_ms=200U};
    assert(threshold_protection_update(&c,&r,1.0F,true,false,0U)==PROTECTION_UNCHANGED);
    assert(threshold_protection_update(&c,&r,1.0F,true,false,100U)==PROTECTION_ENTERED);
    assert(threshold_protection_update(&c,&r,NAN,false,true,200U)==PROTECTION_INVALID);
    assert(c.active);
    (void)threshold_protection_update(&c,&r,3.0F,true,false,300U);
    (void)threshold_protection_update(&c,&r,3.0F,true,false,500U);
    assert(c.active);
    assert(threshold_protection_update(&c,&r,3.0F,true,true,501U)==PROTECTION_EXITED);
}
static void test_sequence(void)
{
    controller_sequence_t s; sequence_inputs_t in={0};
    controller_sequence_init(&s,0U); in.interlock_ok=true;
    controller_sequence_update(&s,&in,0U); assert(s.sm.state==ST_SELF_TEST);
    in.self_test_ok=true;
    controller_sequence_update(&s,&in,10U); assert(s.sm.state==ST_COMMISSIONING_REQUIRED);
    in.commissioned=true;
    controller_sequence_update(&s,&in,20U);
    controller_sequence_update(&s,&in,30U);
    in.sensors_valid=true;
    controller_sequence_update(&s,&in,40U);
    controller_sequence_update(&s,&in,1040U); assert(s.sm.state==ST_DRIVER_INIT);
    controller_sequence_t pending=s;
    in.commissioned=false; in.driver_ready=true;
    controller_sequence_update(&pending,&in,1041U);
    assert(!pending.request_home && pending.sm.state==ST_COMMISSIONING_REQUIRED);
    pending=s; in.commissioned=true; in.sensors_valid=false;
    controller_sequence_update(&pending,&in,1042U);
    assert(!pending.request_home && pending.sm.state==ST_SENSOR_VALIDATION);
    in.sensors_valid=true;
    in.driver_ready=true;
    controller_sequence_update(&s,&in,1050U);
    assert(s.sm.state==ST_HOMING && s.request_home);
    in.valve_referenced=true;
    controller_sequence_update(&s,&in,1060U);
    controller_sequence_update(&s,&in,1070U);
    in.run_enable=true; in.compressor_running=true;
    controller_sequence_update(&s,&in,1080U); assert(s.sm.state==ST_STARTUP_CONTROL);
    controller_sequence_update(&s,&in,6080U); assert(s.sm.state==ST_NORMAL_CONTROL);
    in.emergency=true;
    controller_sequence_update(&s,&in,6090U);
    assert(s.sm.state==ST_EMERGENCY && s.request_backup && !s.allow_auto);
}
static void test_hmi(void)
{
    hmi_t h; hmi_init(&h);
    hmi_input(&h,4U,0U); hmi_input(&h,4U,10U);
    assert(h.screen==HMI_HOME);
    hmi_input(&h,4U,31U); assert(h.screen==HMI_SUPERHEAT);
    hmi_input(&h,4U,1000U); assert(h.screen==HMI_SUPERHEAT);
    hmi_set_access(&h,ACCESS_SERVICE,1000U);
    hmi_input(&h,0U,61000U); assert(h.access==ACCESS_OPERATOR);
    hmi_set_access(&h,ACCESS_INSTALLER,62000U);
    h.screen=HMI_CONTROL; h.editing_target_sh=true;
    hmi_input(&h,4U,122000U); hmi_input(&h,4U,122031U);
    assert(h.access==ACCESS_OPERATOR && !h.editing_target_sh && !h.target_sh_pending);
    hmi_set_access(&h,ACCESS_INSTALLER,123000U); h.target_sh_pending=true;
    hmi_set_access(&h,ACCESS_OPERATOR,123001U);
    assert(!h.target_sh_pending);
}
static void test_sensors(void)
{
    sensor_service_t s; measurement_t m;
    sensor_service_init(&s); sample_ms=100U; sample_value=4.0F;
    sensor_service_update(&s,100U);
    m=sensor_service_get(&s,BSP_SENSOR_SUCTION_PRESSURE);
    assert(m.quality==QUALITY_VALID && m.updated_ms==100U);
    sample_value=8.0F; /* Cached timestamp must not filter a second time. */
    sensor_service_update(&s,200U);
    assert(sensor_service_get(&s,BSP_SENSOR_SUCTION_PRESSURE).value==4.0F);
    sensor_service_update(&s,2100U);
    assert(sensor_service_get(&s,BSP_SENSOR_SUCTION_PRESSURE).quality==QUALITY_INVALID);
    sample_ms=2101U; sample_value=NAN; sensor_service_update(&s,2101U);
    assert(sensor_service_get(&s,BSP_SENSOR_SUCTION_PRESSURE).quality==QUALITY_INVALID);
    sample_value=8.0F; sample_ms=2102U; sensor_service_update(&s,2102U);
    assert(sensor_service_get(&s,BSP_SENSOR_SUCTION_PRESSURE).value==8.0F);
    sample_ok=false; sensor_service_update(&s,2103U);
    assert(sensor_service_get(&s,BSP_SENSOR_SUCTION_PRESSURE).quality==QUALITY_INVALID);
    sample_ok=true; sample_ms=UINT32_MAX-10U; sensor_service_update(&s,5U);
    assert(sensor_service_get(&s,BSP_SENSOR_SUCTION_PRESSURE).quality==QUALITY_VALID);
    assert(sensor_service_get(&s,(bsp_sensor_id_t)-1).quality==QUALITY_INVALID);
}
static void test_device_codecs(void)
{
    uint8_t frame[8]; uint32_t value=0U; float t=123.0F;
    assert(tmc2209_read_request(0U,0U,frame)==ARCTON_OK);
    assert(frame[0]==5U && frame[3]==0x48U);
    assert(tmc2209_write_request(0U,0x6CU,0x10000053UL,frame)==ARCTON_OK);
    assert(frame[2]==0xECU && frame[3]==0x10U && frame[6]==0x53U);
    frame[1]=0xFFU; frame[2]=0x6CU; frame[7]=tmc2209_crc(frame,7U);
    assert(tmc2209_read_reply(0x6CU,frame,8U,&value)==ARCTON_OK);
    assert(value==0x10000053UL);
    frame[4]^=1U;
    assert(tmc2209_read_reply(0x6CU,frame,8U,&value)==ARCTON_E_CRC);
    assert(tmc2209_read_reply(0x6CU,frame,7U,&value)==ARCTON_E_INVALID);
    assert(tmc2209_write_count_matches(255U,0U,1U));
    assert(!tmc2209_write_count_matches(0U,0U,1U));
    assert(pt1000_resistance_to_c(1000.0F,&t)==ARCTON_OK && fabsf(t)<0.001F);
    assert(pt1000_resistance_to_c(1385.055F,&t)==ARCTON_OK && fabsf(t-100.0F)<0.002F);
    assert(pt1000_resistance_to_c(602.5584F,&t)==ARCTON_OK && fabsf(t+100.0F)<0.002F);
    assert(max31865_decode_pt1000(16384U,0U,4000.0F,&t)==ARCTON_OK && fabsf(t)<0.001F);
    assert(max31865_decode_pt1000(16385U,0U,4000.0F,&t)==ARCTON_E_IO);
    assert(max31865_decode_pt1000(16384U,0x80U,4000.0F,&t)==ARCTON_E_IO);
    assert(pt1000_resistance_to_c(NAN,&t)==ARCTON_E_INVALID);
    assert(pt1000_resistance_to_c(0.0F,&t)==ARCTON_E_RANGE);
}
static void app_tick(arcton_board_t *board)
{
    clock_ms+=10U; sample_ms=clock_ms; board->acquired_ms=clock_ms;
    if(busy) { busy=false; completed=true; }
    arcton_app_publish_board(board); arcton_app_process();
}
static void test_application(void)
{
    /* Synthetic P-T fixture, NOT a deployable refrigerant. */
    refrigerant_profile_t r={.id=1U,.point_count=2U,
        .dew={{1.0F,-10.0F},{10.0F,20.0F}},.bubble={{1.0F,-10.0F},{10.0F,20.0F}}};
    valve_profile_t v={.id=1U,.total_steps=600U,.max_steps=600U,
        .max_step_rate_hz=240U,.run_current_a=0.6F,.home_max_steps=628U,
        .opening_is_positive=true};
    arcton_policy_t p={.tuning={2,0.1F,0,0.1F,-30,30,20},.profiles_qualified=true};
    arcton_board_t b={.self_test_ok=true,.commissioned=true,.driver_ready=true,
        .interlock_ok=true,.run_enable=true,.compressor_running=true};
    arcton_snapshot_t s; arcton_config_t cfg; unsigned i,kicks;
    p.rules[0].direction=LIMIT_HIGH; p.rules[1].direction=LIMIT_LOW;
    p.rules[2].direction=LIMIT_LOW; p.rules[3].direction=LIMIT_HIGH;
    clock_ms=0U; sample_ms=0U; sample_value=4.0F; sample_ok=true;
    memset(flash_memory,0xFF,sizeof(flash_memory));
    config_defaults(&cfg); cfg.valve_id=1U; cfg.refrigerant_id=1U;
    assert(config_save_atomic(&cfg)==ARCTON_OK);
    arcton_app_init(&r,&v); assert(arcton_app_set_policy(&p)==ARCTON_OK);
    assert(arcton_history_mount(0U,8192U,NULL)==ARCTON_E_INVALID);
    assert(arcton_history_mount(8192U,8192U,NULL)==ARCTON_OK);
    for(i=0U;i<800U;++i) { app_tick(&b); }
    arcton_app_snapshot(&s);
    assert(s.state==ST_NORMAL_CONTROL && s.referenced && s.position_steps>0);
    assert(s.samples==8U && s.history[7]==100 && s.travel==600U);
    for(i=0U;i<250U;++i) { app_tick(&b); }
    for(i=8192U;i<sizeof(flash_memory);i+=64U) {
        if(flash_memory[i+8]==2U && flash_journal_record_valid(flash_memory+i)) { break; }
    }
    assert(i<sizeof(flash_memory) && flash_memory[i+49]==7U);
    assert(config_load(&cfg)==ARCTON_OK && cfg.valve_id==1U);
    b.driver_fault=true; app_tick(&b); arcton_app_snapshot(&s);
    assert(s.state==ST_EMERGENCY && !s.referenced && backup_output);
    b.driver_fault=false; app_tick(&b); arcton_app_snapshot(&s);
    assert(s.state==ST_EMERGENCY && backup_output);
    b.run_enable=false; b.acknowledge=true; app_tick(&b); b.acknowledge=false;
    for(i=0U;i<200U;++i) { app_tick(&b); }
    arcton_app_snapshot(&s);
    assert(s.state==ST_WAIT_ENABLE && s.referenced && !backup_output);
    {
        uint8_t request[8]={1,6,0,9,2,188},reply[256];
        uint16_t crc=modbus_crc16(request,6);
        request[6]=(uint8_t)crc; request[7]=(uint8_t)(crc>>8);
        assert(arcton_modbus_frame(1,ACCESS_OPERATOR,request,8,reply,256)==5 && reply[2]==1);
        storage_busy=8U;
        app_tick(&b);
        assert(arcton_modbus_frame(1,ACCESS_INSTALLER,request,8,reply,256)==8);
        assert(arcton_request_target(ACCESS_INSTALLER,71)==ARCTON_E_BUSY);
        for(i=0;i<30;i++) { app_tick(&b); }
        assert(config_load(&cfg)==ARCTON_OK && cfg.target_superheat_k==7.0F);
        request[3]=103; request[4]=0; request[5]=231;
        crc=modbus_crc16(request,6);
        request[6]=(uint8_t)crc; request[7]=(uint8_t)(crc>>8);
        assert(arcton_modbus_frame(1,ACCESS_INSTALLER,request,8,reply,256)==5 && reply[2]==1);
        assert(arcton_modbus_frame(1,ACCESS_SERVICE,request,8,reply,256)==8);
        for(i=0;i<30;i++) { app_tick(&b); }
        assert(config_load(&cfg)==ARCTON_OK && cfg.values[PARAM_KP]==231);
        assert(arcton_request_parameter(ACCESS_SERVICE,PARAM_RATE,601)==ARCTON_E_RANGE);
        assert(arcton_service_jog(5,true)==ARCTON_E_AUTH);
        arcton_app_set_hmi_access(ACCESS_SERVICE);
        assert(arcton_service_jog(5,true)==ARCTON_E_STATE);
        b.compressor_running=false; app_tick(&b);
        assert(arcton_service_jog(5,false)==ARCTON_E_AUTH);
        assert(arcton_service_jog(21,true)==ARCTON_E_RANGE);
        assert(arcton_service_jog(5,true)==ARCTON_OK);
        for(i=0;i<5;i++) { app_tick(&b); }
        arcton_app_snapshot(&s);
        assert(s.state==ST_SERVICE_MANUAL && s.position_steps==5);
        for(i=0;i<510;i++) { app_tick(&b); }
        arcton_app_snapshot(&s);
        assert(s.state==ST_WAIT_ENABLE && s.position_steps==p.safe_steps);
        assert(arcton_service_jog(5,true)==ARCTON_OK);
        app_tick(&b); b.interlock_ok=false; app_tick(&b); arcton_app_snapshot(&s);
        assert(!s.referenced && s.state==ST_EMERGENCY && backup_output);
        b.interlock_ok=true; b.acknowledge=true; app_tick(&b); b.acknowledge=false;
        for(i=0;i<200;i++) { app_tick(&b); }
        b.compressor_running=true;
    }
    b.run_enable=true;
    for(i=0U;i<600U;++i) { app_tick(&b); }
    b.commissioned=false; app_tick(&b); arcton_app_snapshot(&s);
    assert(s.state==ST_COMMISSIONING_REQUIRED);
    app_tick(&b);app_tick(&b);arcton_app_snapshot(&s);
    assert(s.position_steps==p.safe_steps && s.referenced);
    kicks=watchdog_kicks; clock_ms+=101U; arcton_app_process();
    arcton_app_snapshot(&s);
    assert(s.timing_fault && watchdog_kicks==kicks && backup_output);
}
void test_services(void);
static void test_library_and_settings(void)
{
    const uint8_t legacy[]={84,67,82,65,1,0,0,0,1,0,0,0,1,0,0,0,0,0,208,64,7,0,0,0,244,5,61,65,84,77,79,67};
    arcton_config_t cfg;
    memset(flash_memory,255,sizeof(flash_memory));
    memcpy(flash_memory,legacy,sizeof(legacy));
    assert(config_load(&cfg)==ARCTON_OK && cfg.target_superheat_k==6.5F && cfg.overrides==0);
    cfg.overrides=1U<<PARAM_LOG; cfg.values[PARAM_LOG]=12;
    assert(config_save_atomic(&cfg)==ARCTON_OK);
    assert(config_load(&cfg)==ARCTON_OK && cfg.values[PARAM_LOG]==12);
    flash_memory[4096+45]^=1U;
    assert(config_load(&cfg)==ARCTON_OK && cfg.overrides==0);
    for(unsigned id=1001;id<=1007;id++) {
        const refrigerant_profile_t *r=refrigerant_lookup(id);
        assert(r && r->name[0]);
        for(unsigned side=0;side<2;side++) {
            const pt_point_t *table=side?r->bubble:r->dew;
            float value;
            assert(refrigerant_saturation_c(r,side,table[0].pressure_bar-0.01F,&value)==ARCTON_E_RANGE);
            for(unsigned n=0;n<41;n++) {
                assert(refrigerant_saturation_c(r,side,table[n].pressure_bar,&value)==ARCTON_OK);
                assert(fabsf(value-table[n].temperature_c)<0.001F);
            }
        }
    }
    assert(!refrigerant_lookup(9001));
    superheat_controller_t c;
    sh_tuning_t t={8,0,0,0.1F,-20,20,50};
    superheat_controller_init(&c,&t); c.adaptive=true;
    for(unsigned n=0;n<5;n++) { (void)superheat_controller_update(&c,n%2?5:7,6,0.5F); }
    assert(superheat_controller_update(&c,7,6,0.5F)==4);
    assert(superheat_controller_update(&c,6,6,0.5F)==0);
    for(unsigned n=0;n<45;n++) { (void)superheat_controller_update(&c,7,6,0.5F); }
    assert(c.reversals==0);
}
int main(void)
{
    test_library_and_settings();
    test_async_save();
    puts("core tests");fflush(stdout);
    test_pid(); test_motion(); test_atomic_save(); test_protection();
    test_sequence(); test_hmi(); test_sensors(); test_device_codecs();
    puts("application tests");fflush(stdout);
    test_application(); test_services();puts("ALL REGRESSIONS PASSED");return 0;
}
