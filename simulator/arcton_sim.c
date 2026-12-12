/* ARCTON EXV-100B software-in-the-loop simulator.
 *
 * This executable links the real portable controller application. The plant,
 * P-T table and valve profile below are synthetic test fixtures and must never
 * be copied into released product configuration data. */
#include "app.h"
#include "bsp_api.h"
#include "config.h"
#include "hmi_view.h"
#include "flash_journal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SIM_FLASH_BYTES 16384U
#define SIM_STEP_MS 10U
#define SIM_VALVE_STEPS 600

typedef enum {
    SCENARIO_NORMAL,
    SCENARIO_LOAD_STEP,
    SCENARIO_SENSOR_FAULT,
    SCENARIO_DRIVER_FAULT,
    SCENARIO_POWER_CYCLE
} scenario_t;

typedef struct {
    bool busy,completed,enabled,opening,jammed;
    uint32_t finish_ms;
    uint32_t pulses;
    int32_t physical_steps;
} motor_t;

typedef struct {
    uint32_t now_ms,last_sensor_ms,watchdog_kicks;
    uint8_t flash[SIM_FLASH_BYTES];
    float pressure_bar,saturation_c,superheat_k,suction_c,load;
    float sensor_pressure,sensor_temperature;
    uint32_t sensor_timestamp;
    bool sensor_valid,backup_output;
    bool fault_led,status_led,comm_led;
    bool power_present,was_power_present;
    access_t hmi_access;
    uint8_t hmi_buttons;
    arcton_board_t board;
    motor_t motor;
} simulation_t;

typedef struct {
    bool reached_run,reached_fault,reached_emergency,backup_seen;
    bool reference_invalidated,rehomed_after_restore;
    float final_error_sum;
    unsigned final_error_count;
    int transitions;
    controller_state_t previous_state;
} verdict_t;

static simulation_t sim;

static const refrigerant_profile_t simulation_refrigerant = {
    .id=9001U,.version=1U,.pressure_reference=PRESSURE_ABSOLUTE,
    .default_side=SATURATION_DEW,.point_count=16U,
    .dew={{1.00F,-30.0F},{1.75F,-25.0F},{2.50F,-20.0F},{3.25F,-15.0F},
          {4.00F,-10.0F},{4.75F,-5.0F},{5.50F,0.0F},{6.25F,5.0F},
          {7.00F,10.0F},{7.75F,15.0F},{8.50F,20.0F},{9.25F,25.0F},
          {10.00F,30.0F},{10.75F,35.0F},{11.50F,40.0F},{12.25F,45.0F}},
    .bubble={{1.00F,-30.0F},{1.75F,-25.0F},{2.50F,-20.0F},{3.25F,-15.0F},
             {4.00F,-10.0F},{4.75F,-5.0F},{5.50F,0.0F},{6.25F,5.0F},
             {7.00F,10.0F},{7.75F,15.0F},{8.50F,20.0F},{9.25F,25.0F},
             {10.00F,30.0F},{10.75F,35.0F},{11.50F,40.0F},{12.25F,45.0F}}
};

static const valve_profile_t simulation_valve = {
    .id=9001U,.version=1U,.total_steps=SIM_VALVE_STEPS,
    .max_step_rate_hz=400U,.run_current_a=0.60F,.hold_current_a=0.15F,
    .opening_is_positive=true,.home_max_steps=650U,.min_steps=0U,
    .max_steps=SIM_VALVE_STEPS
};

static arcton_policy_t simulation_policy(void)
{
    arcton_policy_t p={0};
    p.tuning=(sh_tuning_t){6.0F,0.35F,0.0F,0.15F,-80.0F,80.0F,40.0F};
    p.safe_steps=0; p.profiles_qualified=true;
    p.rules[0]=(protection_rule_t){true,false,LIMIT_HIGH,9.0F,0.3F,1000U,2000U,ACTION_LIMIT_OPENING};
    p.rules[1]=(protection_rule_t){true,false,LIMIT_LOW,1.2F,0.2F,1000U,2000U,ACTION_LIMIT_CLOSING};
    p.rules[2]=(protection_rule_t){true,false,LIMIT_LOW,2.0F,0.5F,500U,2000U,ACTION_LIMIT_OPENING};
    p.rules[3]=(protection_rule_t){true,false,LIMIT_HIGH,22.0F,1.0F,2000U,2000U,ACTION_LIMIT_CLOSING};
    return p;
}

static const char *state_name(controller_state_t s)
{
    static const char *const names[]={"POWER_UP","SELF_TEST","SETUP_REQUIRED",
        "SENSOR_VALIDATION","DRIVER_INIT","HOMING","STANDBY","WAIT_ENABLE",
        "STARTUP","NORMAL","PROTECTION","FAULT","SERVICE","EMERGENCY"};
    return (unsigned)s<ARCTON_ARRAY_LEN(names)?names[(unsigned)s]:"INVALID";
}

static const char *scenario_name(scenario_t s)
{
    static const char *const names[]={"normal","load-step","sensor-fault",
                                      "driver-fault","power-cycle"};
    return (unsigned)s<ARCTON_ARRAY_LEN(names)?names[(unsigned)s]:"invalid";
}

/* ---- Simulated BSP used by the real application ---- */
uint32_t bsp_time_ms(void) { return sim.now_ms; }
bool bsp_rtc_get(bsp_rtc_t *out)
{
    if(out==NULL) { return false; }
    *out=(bsp_rtc_t){2026U,9U,16U,12U,0U,(uint8_t)((sim.now_ms/1000U)%60U)};
    return true;
}
bool bsp_sensor_is_present(bsp_sensor_id_t id)
{ return id==BSP_SENSOR_SUCTION_PRESSURE || id==BSP_SENSOR_SUCTION_RTD; }
bool bsp_sensor_sample(bsp_sensor_id_t id,float *value,uint32_t *acquired)
{
    if(value==NULL || acquired==NULL || !sim.sensor_valid) { return false; }
    if(id==BSP_SENSOR_SUCTION_PRESSURE) { *value=sim.sensor_pressure; }
    else if(id==BSP_SENSOR_SUCTION_RTD) { *value=sim.sensor_temperature; }
    else { return false; }
    *acquired=sim.sensor_timestamp; return true;
}
bool bsp_sensor_read_engineering(bsp_sensor_id_t id,float *value)
{ uint32_t acquired; return bsp_sensor_sample(id,value,&acquired); }
void bsp_exv_set_enable(bool enable) { sim.motor.enabled=enable; }
void bsp_exv_set_direction(bool opening) { sim.motor.opening=opening; }
bool bsp_exv_step_start(uint32_t pulses,uint32_t rate_hz)
{
    uint32_t duration;
    if(pulses==0U || rate_hz==0U || sim.motor.busy || !sim.motor.enabled) { return false; }
    duration=(pulses*1000U+rate_hz-1U)/rate_hz;
    sim.motor.pulses=pulses;sim.motor.finish_ms=sim.now_ms+duration;
    sim.motor.busy=true;sim.motor.completed=false;return true;
}
bool bsp_exv_is_busy(void) { return sim.motor.busy; }
bool bsp_exv_completed_successfully(void) { return sim.motor.completed; }
void bsp_exv_abort(void)
{ sim.motor.busy=false;sim.motor.completed=false;sim.motor.enabled=false; }
bool bsp_tmc_pdn_uart_write(const uint8_t *data,uint16_t length)
{ return data!=NULL && length!=0U; }
bool bsp_tmc_pdn_uart_read(uint8_t *data,uint16_t length,uint32_t timeout_ms)
{ (void)timeout_ms;if(data==NULL||length==0U)return false;memset(data,0,length);return true; }
bool bsp_tmc_get_diag(void) { return sim.board.driver_fault; }
bool bsp_di_read(bsp_di_id_t input)
{
    switch(input) {
    case BSP_DI_COMPRESSOR:return sim.board.compressor_running;
    case BSP_DI_REMOTE_ENABLE:return sim.board.run_enable;
    case BSP_DI_EXTERNAL_FAULT:return sim.board.emergency;
    case BSP_DI_HP_LP_INTERLOCK:return sim.board.interlock_ok;
    default:return false;
    }
}
void bsp_do_set(bsp_do_id_t output,bool value)
{
    if(output==BSP_DO_BACKUP_TRIGGER)sim.backup_output=value;
    else if(output==BSP_DO_FAULT_LED)sim.fault_led=value;
    else if(output==BSP_DO_STATUS_LED)sim.status_led=value;
    else if(output==BSP_DO_COMM_LED)sim.comm_led=value;
}
bool bsp_flash_read(uint32_t address,void *data,uint32_t length)
{
    if(data==NULL || address>SIM_FLASH_BYTES || length>SIM_FLASH_BYTES-address)return false;
    memcpy(data,sim.flash+address,length);return true;
}
bool bsp_flash_write(uint32_t address,const void *data,uint32_t length)
{
    const uint8_t *source=data;uint32_t i;
    if(data==NULL || address>SIM_FLASH_BYTES || length>SIM_FLASH_BYTES-address)return false;
    for(i=0U;i<length;++i)sim.flash[address+i]&=source[i];
    return true;
}
bool bsp_flash_erase(uint32_t address,uint32_t length)
{
    if(length!=4096U || address%4096U!=0U || address>SIM_FLASH_BYTES-length)return false;
    memset(sim.flash+address,0xFF,length);return true;
}
void bsp_modbus_process(void) { }
arcton_status_t bsp_flash_read_step(uint32_t a,void *p,uint32_t n)
{ return bsp_flash_read(a,p,n)?ARCTON_OK:ARCTON_E_IO; }
arcton_status_t bsp_flash_write_step(uint32_t a,const void *p,uint32_t n)
{ return bsp_flash_write(a,p,n)?ARCTON_OK:ARCTON_E_IO; }
arcton_status_t bsp_flash_erase_step(uint32_t a,uint32_t n)
{ return bsp_flash_erase(a,n)?ARCTON_OK:ARCTON_E_IO; }
void bsp_usb_service_process(void) { }
uint8_t bsp_hmi_buttons_read(void) { return sim.hmi_buttons; }
void bsp_hmi_display_begin(void) { }
void bsp_hmi_display_end(void) { }
void bsp_watchdog_kick(void) { ++sim.watchdog_kicks; }

static bool seed_configuration(void)
{
    arcton_config_t c;
    config_defaults(&c);c.refrigerant_id=simulation_refrigerant.id;
    c.valve_id=simulation_valve.id;
    return config_save_atomic(&c)==ARCTON_OK;
}

static bool boot_controller(void)
{
    arcton_policy_t policy=simulation_policy();
    arcton_app_init(&simulation_refrigerant,&simulation_valve);
    if(arcton_history_mount(8192U,8192U,NULL)!=ARCTON_OK) { abort(); }
    return arcton_app_set_policy(&policy)==ARCTON_OK;
}

static void complete_motor(void)
{
    int32_t change;
    if(!sim.motor.busy || sim.motor.jammed || sim.now_ms<sim.motor.finish_ms)return;
    change=sim.motor.opening?(int32_t)sim.motor.pulses:-(int32_t)sim.motor.pulses;
    sim.motor.physical_steps+=change;
    if(sim.motor.physical_steps<0)sim.motor.physical_steps=0;
    if(sim.motor.physical_steps>SIM_VALVE_STEPS)sim.motor.physical_steps=SIM_VALVE_STEPS;
    sim.motor.busy=false;sim.motor.completed=true;
}

static void plant_step(void)
{
    float valve=(float)sim.motor.physical_steps/(float)SIM_VALVE_STEPS;
    float sh_equilibrium=4.0F+14.0F*(1.0F-valve)+4.0F*(sim.load-0.5F);
    float p_equilibrium=3.0F+2.0F*valve+0.8F*(sim.load-0.5F);
    float alpha=(float)SIM_STEP_MS/3000.0F;
    if(sim.backup_output) {
        sim.motor.physical_steps-=2;
        if(sim.motor.physical_steps<0)sim.motor.physical_steps=0;
    }
    sim.superheat_k+=(sh_equilibrium-sim.superheat_k)*alpha;
    sim.pressure_bar+=(p_equilibrium-sim.pressure_bar)*alpha;
    sim.saturation_c=(sim.pressure_bar-1.0F)/0.15F-30.0F;
    sim.suction_c=sim.saturation_c+sim.superheat_k;
    if(sim.now_ms-sim.last_sensor_ms>=100U) {
        float noise=0.02F*sinf((float)sim.now_ms*0.001F);
        sim.last_sensor_ms=sim.now_ms;sim.sensor_timestamp=sim.now_ms;
        sim.sensor_pressure=sim.pressure_bar+noise;
        sim.sensor_temperature=sim.suction_c-noise;
    }
}

static void scenario_inputs(scenario_t scenario)
{
    sim.load=0.5F;sim.sensor_valid=true;sim.motor.jammed=false;
    sim.board.driver_fault=false;sim.board.driver_ready=true;
    sim.board.interlock_ok=true;sim.board.emergency=false;
    sim.board.run_enable=true;sim.board.compressor_running=true;
    sim.board.acknowledge=false;
    if(scenario==SCENARIO_LOAD_STEP && sim.now_ms>=45000U)sim.load=0.82F;
    if(scenario==SCENARIO_SENSOR_FAULT && sim.now_ms>=50000U && sim.now_ms<56000U)
        sim.sensor_valid=false;
    if(scenario==SCENARIO_DRIVER_FAULT && sim.now_ms>=50000U && sim.now_ms<54000U) {
        sim.board.driver_fault=true;sim.board.driver_ready=false;
    }
    if(scenario==SCENARIO_DRIVER_FAULT && sim.now_ms>=54000U)sim.board.run_enable=false;
    if(scenario==SCENARIO_DRIVER_FAULT && sim.now_ms==55000U)sim.board.acknowledge=true;
    if(scenario==SCENARIO_DRIVER_FAULT && sim.now_ms>=65000U)sim.board.run_enable=true;
    if(scenario==SCENARIO_POWER_CYCLE && sim.now_ms>=50000U && sim.now_ms<55000U) {
        sim.board.run_enable=false;sim.board.compressor_running=false;
        sim.board.interlock_ok=false;sim.board.emergency=true;
    }
}

static bool write_header(FILE *f)
{
    return fprintf(f,"time_s,state,physical_steps,estimated_steps,pressure_bar,"
        "suction_c,saturation_c,superheat_k,target_k,alarm_mask,referenced,backup\n")>0;
}

static void write_row(FILE *f,const arcton_snapshot_t *s)
{
    (void)fprintf(f,"%.2f,%s,%ld,%ld,%.4f,%.4f,%.4f,%.4f,%.4f,%lu,%u,%u\n",
        (double)sim.now_ms/1000.0,state_name(s->state),(long)sim.motor.physical_steps,
        (long)s->position_steps,(double)sim.pressure_bar,(double)sim.suction_c,
        (double)sim.saturation_c,(double)sim.superheat_k,(double)s->target_superheat_k,
        (unsigned long)s->alarm_mask,s->referenced?1U:0U,sim.backup_output?1U:0U);
}

static bool run_scenario(scenario_t scenario,uint32_t duration_ms,const char *csv_path)
{
    FILE *csv=NULL;verdict_t v={0};arcton_snapshot_t snapshot={0};uint32_t next_log=0U;
    bool restored=false,passed=false;
    memset(&sim,0,sizeof(sim));memset(sim.flash,0xFF,sizeof(sim.flash));
    sim.pressure_bar=3.2F;sim.superheat_k=16.0F;sim.saturation_c=-15.33F;
    sim.suction_c=0.67F;sim.sensor_pressure=sim.pressure_bar;
    sim.sensor_temperature=sim.suction_c;sim.sensor_valid=true;
    sim.board=(arcton_board_t){.self_test_ok=true,.commissioned=true,
        .driver_ready=true,.run_enable=true,.compressor_running=true,.interlock_ok=true};
    if(!seed_configuration() || !boot_controller()) {
        (void)fprintf(stderr,"Simulator configuration/boot failed.\n");return false;
    }
    if(csv_path!=NULL) {
        csv=fopen(csv_path,"w");
        if(csv==NULL || !write_header(csv)) { if(csv!=NULL)fclose(csv);return false; }
    }
    v.previous_state=ST_POWER_UP;
    for(sim.now_ms=0U;sim.now_ms<=duration_ms;sim.now_ms+=SIM_STEP_MS) {
        scenario_inputs(scenario);
        if(scenario==SCENARIO_POWER_CYCLE && sim.now_ms==55000U) {
            sim.board.interlock_ok=true;sim.board.emergency=false;
            sim.board.self_test_ok=true;sim.board.commissioned=true;
            sim.board.driver_ready=true;sim.board.run_enable=false;
            sim.motor.busy=false;sim.motor.completed=false;sim.motor.enabled=false;
            if(!boot_controller()) { if(csv!=NULL)fclose(csv);return false; }
            restored=true;
        }
        if(scenario==SCENARIO_POWER_CYCLE && sim.now_ms>=65000U) {
            sim.board.run_enable=true;sim.board.compressor_running=true;
        }
        complete_motor();plant_step();
        sim.board.acquired_ms=sim.now_ms;
        arcton_app_publish_board(&sim.board);arcton_app_process();
        arcton_app_snapshot(&snapshot);
        if(snapshot.state!=v.previous_state) { ++v.transitions;v.previous_state=snapshot.state; }
        if(snapshot.state==ST_NORMAL_CONTROL)v.reached_run=true;
        if(snapshot.state==ST_FAULT)v.reached_fault=true;
        if(snapshot.state==ST_EMERGENCY)v.reached_emergency=true;
        if(sim.backup_output)v.backup_seen=true;
        if((scenario==SCENARIO_DRIVER_FAULT || scenario==SCENARIO_POWER_CYCLE) &&
           sim.now_ms>=50000U && !snapshot.referenced)v.reference_invalidated=true;
        if(restored && snapshot.referenced)v.rehomed_after_restore=true;
        if(sim.now_ms+20000U>=duration_ms && snapshot.state==ST_NORMAL_CONTROL) {
            v.final_error_sum+=fabsf(sim.superheat_k-snapshot.target_superheat_k);
            ++v.final_error_count;
        }
        if(csv!=NULL && sim.now_ms>=next_log) { write_row(csv,&snapshot);next_log+=100U; }
    }
    if(csv!=NULL)fclose(csv);
    switch(scenario) {
    case SCENARIO_NORMAL:
        passed=v.reached_run && snapshot.state==ST_NORMAL_CONTROL &&
               v.final_error_count!=0U && v.final_error_sum/(float)v.final_error_count<1.5F;
        break;
    case SCENARIO_LOAD_STEP:
        passed=v.reached_run && snapshot.state==ST_NORMAL_CONTROL &&
               v.final_error_count!=0U && v.final_error_sum/(float)v.final_error_count<2.0F;
        break;
    case SCENARIO_SENSOR_FAULT:
        passed=v.reached_run && v.reached_fault && snapshot.state==ST_FAULT;
        break;
    case SCENARIO_DRIVER_FAULT:
        passed=v.reached_run && v.reached_emergency && v.backup_seen &&
               v.reference_invalidated;
        break;
    case SCENARIO_POWER_CYCLE:
        passed=v.reached_run && v.reached_emergency && v.reference_invalidated &&
               v.rehomed_after_restore && snapshot.state==ST_NORMAL_CONTROL;
        break;
    default:break;
    }
    (void)printf("%-13s %s  final=%s SH=%.2fK valve=%ld/%d transitions=%d watchdog=%lu\n",
        scenario_name(scenario),passed?"PASS":"FAIL",state_name(snapshot.state),
        (double)sim.superheat_k,(long)sim.motor.physical_steps,SIM_VALVE_STEPS,
        v.transitions,(unsigned long)sim.watchdog_kicks);
    return passed;
}

static bool parse_scenario(const char *name,scenario_t *scenario)
{
    unsigned i;
    for(i=0U;i<=SCENARIO_POWER_CYCLE;++i) {
        if(strcmp(name,scenario_name((scenario_t)i))==0) {
            *scenario=(scenario_t)i;return true;
        }
    }
    return false;
}

static bool interactive_initialize(void)
{
    memset(&sim,0,sizeof(sim));memset(sim.flash,0xFF,sizeof(sim.flash));
    sim.pressure_bar=3.2F;sim.superheat_k=16.0F;sim.saturation_c=-15.33F;
    sim.suction_c=0.67F;sim.sensor_pressure=sim.pressure_bar;
    sim.sensor_temperature=sim.suction_c;sim.sensor_valid=true;
    sim.power_present=true;sim.was_power_present=true;sim.load=0.5F;
    sim.hmi_access=ACCESS_OPERATOR;
    sim.board=(arcton_board_t){.self_test_ok=true,.commissioned=true,
        .driver_ready=true,.run_enable=true,.compressor_running=true,.interlock_ok=true};
    return seed_configuration() && boot_controller();
}

static void interactive_emit(void)
{
    arcton_snapshot_t s={0};arcton_app_snapshot(&s);
    hmi_view_t view;
    uint16_t pixels[240],previous=0U;
    unsigned x,y,run=0U;
    bool first=true;
    hmi_build_view(&view,(hmi_screen_t)s.hmi_screen,&s);
    (void)printf("{\"time_ms\":%lu,\"state\":\"%s\",\"state_id\":%u,"
        "\"screen\":%u,\"physical_steps\":%ld,\"estimated_steps\":%ld,"
        "\"pressure_bar\":%.4f,\"suction_c\":%.4f,\"saturation_c\":%.4f,"
        "\"superheat_k\":%.4f,\"target_k\":%.4f,\"alarm_mask\":%lu,"
        "\"referenced\":%s,\"backup\":%s,\"motor_enabled\":%s,"
        "\"hmi_access\":%u,\"hmi_editing\":%s,\"menu\":%u,\"selection\":%u,\"setting\":%u,"
        "\"sensor_valid\":%s,\"power_present\":%s,\"load\":%.3f,"
        "\"frame_format\":\"rgb565-rle\",\"frame_width\":240,\"frame_height\":320,\"frame\":[",
        (unsigned long)sim.now_ms,state_name(s.state),(unsigned)s.state,
        (unsigned)s.hmi_screen,(long)sim.motor.physical_steps,(long)s.position_steps,
        (double)sim.pressure_bar,(double)sim.suction_c,(double)sim.saturation_c,
        (double)sim.superheat_k,(double)s.target_superheat_k,
        (unsigned long)s.alarm_mask,s.referenced?"true":"false",
        sim.backup_output?"true":"false",sim.motor.enabled?"true":"false",
        (unsigned)s.hmi_access,s.hmi_editing?"true":"false",
        (unsigned)s.menu,(unsigned)s.selection,(unsigned)s.settings[s.selection],
        sim.sensor_valid?"true":"false",sim.power_present?"true":"false",
        (double)sim.load);
    /* Pixels come from the exact portable firmware renderer, not a browser UI.
     * RLE pairs are [pixel_count, RGB565_color]. No simulated feedback is added. */
    for(y=0U;y<320U;++y) {
        hmi_view_scanline(&view,y,pixels);
        for(x=0U;x<240U;++x) {
            uint16_t color=sim.power_present?pixels[x]:0U;
            if(run!=0U && color!=previous) {
                (void)printf("%s%u,%u",first?"":",",run,(unsigned)previous);
                first=false;run=0U;
            }
            previous=color;++run;
        }
    }
    (void)printf("%s%u,%u]}\n",first?"":",",run,(unsigned)previous);
    (void)fflush(stdout);
}

static void interactive_advance(uint32_t advance_ms,float load,bool compressor,
                                bool enable,bool sensor_ok,bool driver_ok,
                                bool power,uint8_t buttons,access_t access)
{
    uint32_t elapsed;
    sim.load=load;sim.sensor_valid=sensor_ok;sim.power_present=power;
    if(access!=sim.hmi_access) { sim.hmi_access=access;arcton_app_set_hmi_access(access); }
    sim.hmi_buttons=buttons;
    for(elapsed=0U;elapsed<advance_ms;elapsed+=SIM_STEP_MS) {
        sim.now_ms+=SIM_STEP_MS;
        if(!sim.was_power_present && sim.power_present) {
            sim.motor.busy=false;sim.motor.completed=false;sim.motor.enabled=false;
            (void)boot_controller();
        }
        if(!sim.power_present) {
            /* Represents the independent backup energy/driver path, not MCU code. */
            bsp_exv_abort();sim.backup_output=true;plant_step();
            sim.was_power_present=false;continue;
        }
        complete_motor();
        sim.board.acquired_ms=sim.now_ms;sim.board.self_test_ok=true;
        sim.board.commissioned=true;sim.board.driver_ready=driver_ok;
        sim.board.driver_fault=!driver_ok;sim.board.run_enable=enable;
        sim.board.compressor_running=compressor;sim.board.interlock_ok=true;
        sim.board.emergency=false;sim.board.acknowledge=false;
        plant_step();arcton_app_publish_board(&sim.board);arcton_app_process();
        sim.was_power_present=true;
    }
}

static int interactive_mode(void)
{
    char line[256];
    setvbuf(stdout,NULL,_IONBF,0);
    if(!interactive_initialize())return 1;
    interactive_emit();
    while(fgets(line,sizeof(line),stdin)!=NULL) {
        unsigned long advance=0UL;double load=0.5;unsigned compressor=1U,enable=1U;
        unsigned sensor=1U,driver=1U,power=1U,buttons=0U,access=0U;
        if(sscanf(line,"STEP %lu %lf %u %u %u %u %u %u",&advance,&load,
                  &compressor,&enable,&sensor,&driver,&power,&buttons)>=8 &&
           advance>=SIM_STEP_MS && advance<=5000UL && load>=0.0 && load<=1.0 &&
           buttons<=15U) {
            /* Optional ninth field is a simulator-only authenticated test tier.
             * The production application can only receive this from auth service. */
            (void)sscanf(line,"STEP %lu %lf %u %u %u %u %u %u %u",&advance,&load,
                         &compressor,&enable,&sensor,&driver,&power,&buttons,&access);
            if(access>(unsigned)ACCESS_FACTORY) { (void)printf("{\"error\":\"invalid access\"}\n");continue; }
            interactive_advance((uint32_t)advance,(float)load,compressor!=0U,
                enable!=0U,sensor!=0U,driver!=0U,power!=0U,(uint8_t)buttons,(access_t)access);
            interactive_emit();
        } else if(strncmp(line,"EXPORT",6U)==0) {
            char csv[256];
            printf("{\"rows\":[\"seq,utc,uptime_ms,type,fault,detail,bar_abs,suction_c,dew_c,sh_k,target_k,steps,alarms,state,compressor\"");
            for(unsigned a=8192;a<SIM_FLASH_BYTES;a+=64) {
                if(journal_csv(sim.flash+a,csv,sizeof(csv))==ARCTON_OK) { printf(",\"%s\"",csv); }
            }
            puts("]}");
        } else if(strncmp(line,"RESET",5U)==0) {
            (void)interactive_initialize();interactive_emit();
        } else {
            (void)printf("{\"error\":\"invalid command\"}\n");
        }
    }
    return 0;
}

int main(int argc,char **argv)
{
    scenario_t selected=SCENARIO_NORMAL;uint32_t duration_ms=100000U;
    const char *csv=NULL;bool all=false,ok=true;int i;
    if(argc==2 && strcmp(argv[1],"--interactive")==0)return interactive_mode();
    for(i=1;i<argc;++i) {
        if(strcmp(argv[i],"--all")==0)all=true;
        else if(strcmp(argv[i],"--scenario")==0 && i+1<argc) {
            if(!parse_scenario(argv[++i],&selected)) { fprintf(stderr,"Unknown scenario.\n");return 2; }
        } else if(strcmp(argv[i],"--duration")==0 && i+1<argc) {
            double seconds=strtod(argv[++i],NULL);
            if(seconds<1.0 || seconds>3600.0) { fprintf(stderr,"Duration must be 1..3600 s.\n");return 2; }
            duration_ms=(uint32_t)(seconds*1000.0);
        } else if(strcmp(argv[i],"--csv")==0 && i+1<argc)csv=argv[++i];
        else {
            fprintf(stderr,"Usage: arcton_sim [--all] [--scenario NAME] [--duration SEC] [--csv FILE]\n");
            return 2;
        }
    }
    puts("ARCTON EXV-100B SIL simulator (synthetic plant; actual portable firmware)");
    if(all) {
        scenario_t s;
        for(s=SCENARIO_NORMAL;s<=SCENARIO_POWER_CYCLE;s=(scenario_t)((unsigned)s+1U))
            ok=run_scenario(s,duration_ms,NULL)&&ok;
    } else ok=run_scenario(selected,duration_ms,csv);
    return ok?0:1;
}
