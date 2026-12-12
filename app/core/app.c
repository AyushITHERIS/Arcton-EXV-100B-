#include "app.h"
#include "bsp_api.h"
#include "config.h"
#include "hmi.h"
#include "logging.h"
#include "sensor_service.h"
#include "service.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

/* Cooperative main-loop owner. Board services and bus drivers must be bounded.
 * No dummy profile or readiness is substituted when commissioning is incomplete. */
static struct {
    sensor_service_t sensors;
    exv_motion_t exv;
    controller_sequence_t sequence;
    protection_channel_t protection[4];
    superheat_controller_t sh;
    hmi_t hmi;
    arcton_config_t config;
    config_save_t save;
    flash_journal_t journal;
    bool journal_busy,driver_fault;
    bool manual;
    uint32_t manual_since;
    int32_t manual_target;
    uint32_t last_sample,last_trend;
    arcton_policy_t policy;
    arcton_board_t board;
    arcton_snapshot_t view;
    const refrigerant_profile_t *ref;
    uint32_t last_fast,last_service,last_control;
    bool initialized,policy_ok,config_ok,board_seen,timing_fault,home_pending,safe_pending;
} app;

static void apply_settings(void)
{
    sh_tuning_t *t=&app.policy.tuning;
    uint16_t *v=app.view.settings;
    uint16_t initial[PARAM_COUNT]={0,0,(uint16_t)fminf(500,t->deadband_k*100+0.5F),
        (uint16_t)fminf(30000,t->kp*100+0.5F),(uint16_t)fminf(30000,t->ki*100+0.5F),
        (uint16_t)fminf(30000,t->kd*100+0.5F),(uint16_t)fminf(30000,t->max_delta_steps),0,10,0,0};
    initial[0]=initial[1]=(uint16_t)lroundf(app.config.target_superheat_k*10);
    for(unsigned i=0;i<PARAM_COUNT;i++) {
        v[i]=(app.config.overrides&(1U<<i))?app.config.values[i]:initial[i];
        app.hmi.settings[i]=v[i];
    }
    if(app.config.overrides&(1U<<PARAM_DEADBAND)) { t->deadband_k=v[2]/100.0F; }
    if(app.config.overrides&(1U<<PARAM_KP)) { t->kp=v[3]/100.0F; }
    if(app.config.overrides&(1U<<PARAM_KI)) { t->ki=v[4]/100.0F; }
    if(app.config.overrides&(1U<<PARAM_KD)) { t->kd=v[5]/100.0F; }
    if(app.config.overrides&(1U<<PARAM_RATE)) { t->max_delta_steps=v[6]; }
    superheat_controller_init(&app.sh,t);
}

static bool tuning_valid(const sh_tuning_t *t)
{
    return isfinite(t->kp) && t->kp>=0.0F && t->kp<=1000.0F &&
        isfinite(t->ki) && t->ki>=0.0F && t->ki<=1000.0F &&
        isfinite(t->kd) && t->kd>=0.0F && t->kd<=1000.0F &&
        isfinite(t->deadband_k) && t->deadband_k>=0.0F &&
        isfinite(t->integral_min) && isfinite(t->integral_max) &&
        t->integral_min<=0.0F && t->integral_max>=0.0F &&
        isfinite(t->max_delta_steps) && t->max_delta_steps>0.0F &&
        t->max_delta_steps<=65535.0F;
}

void arcton_app_init(const refrigerant_profile_t *r,const valve_profile_t *v)
{
    uint32_t now=bsp_time_ms();
    memset(&app,0,sizeof(app));
    app.ref=r;
    /* Disable motion BEFORE any potentially slow configuration read. */
    exv_motion_init(&app.exv,v);
    app.config_ok=config_load(&app.config)==ARCTON_OK;
    if(!app.config_ok) { config_defaults(&app.config); }
    if(!r && app.config_ok) { app.ref=r=refrigerant_lookup(app.config.refrigerant_id); }
    sensor_service_init(&app.sensors);
    logging_init();
    controller_sequence_init(&app.sequence,now);
    hmi_init(&app.hmi);
    app.last_fast=now; app.last_service=now; app.last_control=now;
    app.last_sample=now; app.last_trend=now;
    if(r!=NULL) {
        app.view.refrigerant_id=r->id;
        memcpy(app.view.refrigerant_name,r->name,15);
    }
    apply_settings();
    if(v!=NULL) {
        app.view.valve_id=v->id; app.view.travel=v->total_steps;
        app.view.home_steps=v->home_max_steps; app.view.step_rate=v->max_step_rate_hz;
        app.view.run_current=v->run_current_a;
    }
    app.initialized=true;
}

arcton_status_t arcton_app_set_policy(const arcton_policy_t *p)
{
    unsigned i;
    if(!app.initialized || p==NULL || !tuning_valid(&p->tuning) ||
       !valve_profile_is_valid(app.exv.profile) ||
       !refrigerant_profile_is_valid(app.ref) ||
       p->safe_steps<0 || p->safe_steps>app.exv.profile->total_steps) {
        return ARCTON_E_INVALID;
    }
    if(app.manual || app.save.pending || app.board.run_enable || app.exv.state==EXV_MOVING ||
       app.exv.state==EXV_HOMING) { return ARCTON_E_BUSY; }
    for(i=0U;i<4U;++i) {
        protection_channel_t c={0};
        const protection_rule_t *r=&p->rules[i];
        limit_direction_t direction=(i==0U || i==3U) ? LIMIT_HIGH : LIMIT_LOW;
        if(r->direction!=direction || (unsigned)r->action>ACTION_APPLICATION_SAFE ||
           threshold_protection_update(&c,r,r->threshold,true,false,0U)==PROTECTION_INVALID) {
            return ARCTON_E_RANGE;
        }
    }
    app.policy=*p; app.policy_ok=true;
    memset(app.protection,0,sizeof(app.protection));
    apply_settings();
    return ARCTON_OK;
}

void arcton_app_publish_board(const arcton_board_t *b)
{
    if(b!=NULL && app.initialized) {
        app.board=*b; app.board_seen=true;
    }
}

void arcton_app_snapshot(arcton_snapshot_t *out)
{
    if(out!=NULL) { *out=app.view; }
}
void arcton_app_set_hmi_access(access_t access)
{
    if(app.initialized) { hmi_set_access(&app.hmi,access,bsp_time_ms()); }
}

static bool measurements(uint32_t now)
{
    measurement_t p=sensor_service_get(&app.sensors,BSP_SENSOR_SUCTION_PRESSURE);
    measurement_t t=sensor_service_get(&app.sensors,BSP_SENSOR_SUCTION_RTD);
    app.view.pressure=p; app.view.suction_temperature=t;
    app.view.measurement_valid=false;
    if(p.quality!=QUALITY_VALID || t.quality!=QUALITY_VALID ||
       (uint32_t)(now-p.updated_ms)>=2000U || (uint32_t)(now-t.updated_ms)>=3000U ||
       refrigerant_saturation_c(app.ref,SATURATION_DEW,p.value,
                               &app.view.saturation_c)!=ARCTON_OK ||
       superheat_calculate(t.value,app.view.saturation_c,
                           &app.view.actual_superheat_k)!=ARCTON_OK) { return false; }
    app.view.measurement_valid=true;
    return true;
}

static arcton_status_t track_io(arcton_status_t result)
{
    app.journal_busy=result==ARCTON_E_BUSY;
    return result;
}
static arcton_status_t history_read(void *ctx,uint32_t a,void *p,uint32_t n)
{ (void)ctx; return track_io(bsp_flash_read_step(a,p,n)); }
static arcton_status_t history_write(void *ctx,uint32_t a,const void *p,uint32_t n)
{ (void)ctx; return track_io(bsp_flash_write_step(a,p,n)); }
static arcton_status_t history_erase(void *ctx,uint32_t a,uint32_t n)
{ (void)ctx; return track_io(bsp_flash_erase_step(a,n)); }
arcton_status_t arcton_history_mount(uint32_t base,uint32_t size,uint32_t (*utc)(void))
{
    journal_storage_t storage={NULL,history_read,history_write,history_erase,base,size};
    if(!app.initialized || app.journal.storage.read!=NULL) { return ARCTON_E_STATE; }
    if(flash_journal_init(&app.journal,&storage)!=ARCTON_OK) { return ARCTON_E_INVALID; }
    logging_attach(&app.journal,utc);
    return ARCTON_OK;
}
static void capture_history(uint32_t now)
{
    arcton_snapshot_t *s=&app.view;
    if((uint32_t)(now-app.last_sample)>=1000U) {
        app.last_sample=now;
        if(s->samples==60U) { memmove(s->history,s->history+1,59U*sizeof(int16_t)); }
        else { ++s->samples; }
        s->history[s->samples-1U]=s->measurement_valid && fabsf(s->actual_superheat_k)<3276.0F?
            (int16_t)lroundf(s->actual_superheat_k*10.0F):INT16_MIN;
    }
    if(app.journal.storage.read!=NULL && (uint32_t)(now-app.last_trend)>=1000U*s->settings[PARAM_LOG]) {
        /* Type 2 v1: little-endian milliseconds, five IEEE floats, steps,
         * alarms, state and validity flags. Zeroed invalid fields are masked. */
        uint8_t payload[34]={0};
        app.last_trend=now;
        memcpy(payload,&now,4);
        if(s->measurement_valid) {
            memcpy(payload+4,&s->pressure.value,4); memcpy(payload+8,&s->suction_temperature.value,4);
            memcpy(payload+12,&s->saturation_c,4); memcpy(payload+16,&s->actual_superheat_k,4);
        }
        memcpy(payload+20,&s->target_superheat_k,4);
        if(s->referenced) { memcpy(payload+24,&s->position_steps,4); }
        memcpy(payload+28,&s->alarm_mask,4); payload[32]=(uint8_t)s->state;
        payload[33]=(uint8_t)(s->measurement_valid | (s->referenced<<1) | (s->compressor<<2));
        (void)logging_enqueue(2U,payload,sizeof(payload));
    }
    s->dropped_logs=logging_dropped();
}

void arcton_service_stop(void) { app.manual=false; }
arcton_status_t arcton_service_jog(int32_t target,bool confirmed)
{
    if(!confirmed || app.hmi.access<ACCESS_SERVICE) { return ARCTON_E_AUTH; }
    if(app.sequence.sm.state!=ST_WAIT_ENABLE || app.save.pending || app.manual ||
       app.safe_pending || app.exv.state!=EXV_READY || app.board.run_enable ||
       app.board.compressor_running || !app.view.commissioned || !app.view.measurement_valid ||
       !app.view.driver_ready || app.view.alarm_mask || !app.exv.profile) { return ARCTON_E_STATE; }
    if(target<app.exv.profile->min_steps || target>app.exv.profile->max_steps ||
       fabsf((float)(target-app.exv.position_steps))>app.policy.tuning.max_delta_steps) {
        return ARCTON_E_RANGE;
    }
    app.manual=true; app.manual_target=target; app.manual_since=bsp_time_ms();
    return ARCTON_OK;
}
static void fast_cycle(uint32_t now)
{
    sequence_inputs_t in={0};
    controller_state_t previous=app.sequence.sm.state;
    bool fresh=app.board_seen && (uint32_t)(now-app.board.acquired_ms)<500U;
    bool no_open=false,no_close=false,stop=false,hard,valid;
    unsigned i;
    exv_motion_update(&app.exv);
    valid=measurements(now);
    if(valid==((app.view.alarm_mask&16U)!=0U)) { logging_event(FAULT_SENSOR,valid?0U:1U,now); }
    if(fresh && app.driver_fault!=app.board.driver_fault) {
        app.driver_fault=app.board.driver_fault;
        logging_event(FAULT_DRIVER,app.driver_fault?1U:0U,now);
    }
    app.view.alarm_mask=0U;
    if(app.policy_ok) {
        for(i=0U;i<4U;++i) {
            const protection_rule_t *r=&app.policy.rules[i];
            float value=i<2U ? app.view.pressure.value : app.view.actual_superheat_k;
            bool sample_valid=i<2U ? app.view.pressure.quality==QUALITY_VALID &&
                (uint32_t)(now-app.view.pressure.updated_ms)<2000U : valid;
            protection_transition_t event=threshold_protection_update(
                &app.protection[i],r,value,sample_valid,
                fresh && app.board.acknowledge,now);
            if(event==PROTECTION_ENTERED || event==PROTECTION_EXITED) {
                logging_event((fault_t)(FAULT_MOP+i),
                              event==PROTECTION_ENTERED ? 1U : 0U,now);
            }
            if(app.protection[i].active) {
                app.view.alarm_mask|=1UL<<i;
                no_open=no_open || r->action==ACTION_LIMIT_OPENING;
                no_close=no_close || r->action==ACTION_LIMIT_CLOSING;
                stop=stop || r->action==ACTION_STOP || r->action==ACTION_APPLICATION_SAFE;
            }
        }
    }
    hard=app.timing_fault || !fresh || app.board.emergency ||
         !app.board.interlock_ok || app.board.driver_fault;
    /* Explicit stopped acknowledgement discards software motion-fault state.
     * It does not restore position: subsequent startup must home again. */
    if(!hard && app.board.acknowledge && !app.board.run_enable &&
       app.board.self_test_ok && app.board.driver_ready && valid && !stop &&
       (previous==ST_FAULT || previous==ST_EMERGENCY) && app.exv.state==EXV_FAULT) {
        exv_motion_init(&app.exv,app.exv.profile);
    }
    in.commissioned=app.policy_ok && app.policy.profiles_qualified &&
        app.config_ok && fresh && app.board.commissioned &&
        app.ref!=NULL && app.exv.profile!=NULL &&
        app.config.refrigerant_id==app.ref->id &&
        app.config.valve_id==app.exv.profile->id;
    in.self_test_ok=fresh && app.board.self_test_ok && !app.timing_fault;
    in.sensors_valid=valid;
    in.driver_ready=fresh && app.board.driver_ready && !app.board.driver_fault;
    in.valve_referenced=app.exv.referenced;
    in.homing_failed=app.exv.state==EXV_FAULT;
    in.run_enable=fresh && app.board.run_enable;
    in.compressor_running=fresh && app.board.compressor_running && !app.save.pending;
    app.view.compressor=fresh && app.board.compressor_running;
    app.view.driver_ready=in.driver_ready;
    app.view.commissioned=in.commissioned;
    app.view.interlock_ok=fresh && app.board.interlock_ok;
    in.interlock_ok=fresh && app.board.interlock_ok;
    in.emergency=hard;
    in.protection_active=stop;
    in.manual_authorized=app.hmi.access>=ACCESS_SERVICE && in.commissioned &&
        in.driver_ready && in.self_test_ok && valid && !hard && !app.view.alarm_mask &&
        !app.board.run_enable && !app.board.compressor_running && !app.save.pending &&
        (uint32_t)(now-app.manual_since)<5000U &&
        (uint32_t)(now-app.hmi.last_activity_ms)<60000U;
    if(!in.manual_authorized) { app.manual=false; }
    in.manual_requested=app.manual;
    in.acknowledge=fresh && app.board.acknowledge;
    controller_sequence_update(&app.sequence,&in,now);
    if(app.sequence.sm.state!=ST_SERVICE_MANUAL) { app.manual=false; }
    app.board.acknowledge=false;
    if(previous!=app.sequence.sm.state) {
        logging_event(FAULT_NONE,(uint16_t)(0x100U+(unsigned)app.sequence.sm.state),now);
    }
    app.view.driver_init_requested=app.sequence.request_driver_init && !hard;
    app.view.backup_requested=app.sequence.request_backup || hard;
    if(app.sequence.request_stop) { app.safe_pending=true; }
    if(hard || app.view.backup_requested) {
        app.home_pending=false;
        if(app.exv.state==EXV_MOVING || app.exv.state==EXV_HOMING || app.exv.referenced) {
            exv_motion_abort(&app.exv);
        } else { bsp_exv_set_enable(false); }
    } else {
        if(previous==ST_SERVICE_MANUAL && !app.manual && app.exv.state==EXV_MOVING) {
            exv_motion_abort(&app.exv);
        }
        if(app.sequence.allow_manual && app.exv.state==EXV_READY &&
           app.exv.position_steps!=app.manual_target) {
            if(exv_motion_move_to(&app.exv,app.manual_target)!=ARCTON_OK) { exv_motion_abort(&app.exv); }
        }
        if(app.sequence.request_stop && app.exv.state==EXV_HOMING) {
            exv_motion_abort(&app.exv);
        }
        if(app.sequence.request_home) { app.home_pending=true; }
        if(app.home_pending && app.sequence.sm.state==ST_HOMING &&
           app.exv.state!=EXV_MOVING && app.exv.state!=EXV_HOMING) {
            if(exv_motion_home(&app.exv)!=ARCTON_OK) { exv_motion_abort(&app.exv); }
            app.home_pending=false;
        }
        if(app.sequence.sm.state!=ST_HOMING) { app.home_pending=false; }
        /* Finish a bounded in-flight command before controlled stop positioning.
         * Emergency/driver faults above abort immediately and invalidate reference. */
        if(app.policy_ok && app.policy.profiles_qualified && app.exv.referenced &&
           in.driver_ready && app.exv.state==EXV_READY &&
           (app.safe_pending || app.sequence.sm.state==ST_STANDBY ||
            app.sequence.sm.state==ST_WAIT_ENABLE)) {
            if(app.exv.position_steps==app.policy.safe_steps) { app.safe_pending=false; }
            else {
                app.safe_pending=true;
                if(exv_motion_move_safe(&app.exv,app.policy.safe_steps)!=ARCTON_OK) {
                    exv_motion_abort(&app.exv);
                }
            }
        }
        if(app.sequence.allow_auto && !app.safe_pending && app.exv.state==EXV_READY &&
           (uint32_t)(now-app.last_control)>=500U) {
            uint32_t elapsed=now-app.last_control;
            superheat_controller_t saved=app.sh;
            int32_t delta,target;
            app.last_control=now;
            if(elapsed>2000U) {
                superheat_controller_init(&app.sh,&app.policy.tuning);
                elapsed=500U;
            }
            app.sh.adaptive=app.view.settings[PARAM_ADAPT] && app.sequence.sm.state==ST_NORMAL_CONTROL &&
                !app.view.alarm_mask;
            float reference=app.sequence.sm.state==ST_STARTUP_CONTROL?
                app.view.settings[PARAM_STARTUP]/10.0F:app.config.target_superheat_k;
            delta=superheat_controller_update(&app.sh,app.view.actual_superheat_k,
                reference,(float)elapsed/1000.0F);
            target=app.exv.position_steps+delta;
            if(target<app.exv.profile->min_steps) { target=app.exv.profile->min_steps; }
            if(target>app.exv.profile->max_steps) { target=app.exv.profile->max_steps; }
            if((no_open && target>app.exv.position_steps) ||
               (no_close && target<app.exv.position_steps)) {
                app.sh=saved;
            } else {
                if(target!=app.exv.position_steps+delta) { app.sh.integral=saved.integral; }
                if(exv_motion_move_to(&app.exv,target)!=ARCTON_OK) { app.sh=saved; }
            }
        } else if(!app.sequence.allow_auto) {
            superheat_controller_init(&app.sh,&app.policy.tuning);
            app.last_control=now;
        }
    }
    app.view.state=app.sequence.sm.state; app.view.motion=app.exv.state;
    app.view.position_steps=app.exv.position_steps; app.view.referenced=app.exv.referenced;
    app.view.target_superheat_k=app.config.target_superheat_k;
    app.view.timing_fault=app.timing_fault; app.view.policy_valid=app.policy_ok;
    if(!valid) { app.view.alarm_mask|=1UL<<4U; }
    if(hard || app.exv.state==EXV_FAULT) { app.view.alarm_mask|=1UL<<5U; }
    bsp_do_set(BSP_DO_BACKUP_TRIGGER,app.view.backup_requested);
    bsp_do_set(BSP_DO_FAULT_LED,app.view.alarm_mask!=0U);
    bsp_do_set(BSP_DO_STATUS_LED,app.sequence.allow_auto);
    capture_history(now);
}

arcton_status_t arcton_request_target(access_t access,uint16_t tenths)
{
    return arcton_request_parameter(access,PARAM_TARGET,tenths);
}

arcton_status_t arcton_request_parameter(access_t access,unsigned id,uint16_t tenths)
{
    arcton_config_t candidate=app.config;
    if(id>=PARAM_COUNT) { return ARCTON_E_INVALID; }
    if(access<parameters[id].role || (unsigned)access>ACCESS_FACTORY) { return ARCTON_E_AUTH; }
    if(tenths<parameters[id].min || tenths>parameters[id].max) { return ARCTON_E_RANGE; }
    if(!app.initialized || !app.config_ok || !app.board_seen || !app.view.commissioned ||
       (uint32_t)(bsp_time_ms()-app.board.acquired_ms)>=500U ||
       app.board.emergency || app.board.driver_fault || !app.board.interlock_ok ||
       app.timing_fault || (app.board.run_enable && app.board.compressor_running) ||
       (app.sequence.sm.state!=ST_STANDBY && app.sequence.sm.state!=ST_WAIT_ENABLE)) {
        return ARCTON_E_STATE;
    }
    if(app.save.pending || app.manual || app.hmi.editing_target_sh || app.safe_pending ||
       app.exv.state!=EXV_READY) { return ARCTON_E_BUSY; }
    if(id==PARAM_TARGET) { candidate.target_superheat_k=(float)tenths/10.0F; }
    else {
        if(id==PARAM_RATE && (!app.exv.profile || tenths>app.exv.profile->total_steps)) { return ARCTON_E_RANGE; }
        candidate.values[id]=tenths; candidate.overrides|=(uint16_t)(1U<<id);
    }
    return config_save_begin(&app.save,&candidate);
}

void arcton_app_process(void)
{
    uint32_t now=bsp_time_ms();
    bool progressed=false;
    if(!app.initialized) { return; }
    if((uint32_t)(now-app.last_fast)>100U) { app.timing_fault=true; }
    if((uint32_t)(now-app.last_service)>=100U) {
        app.last_service=now;
        sensor_service_update(&app.sensors,now);
    }
    if((uint32_t)(now-app.last_fast)>=10U) {
        app.last_fast=now;
        fast_cycle(now);
        progressed=true;
    }
    /* Navigation is bounded; transport/UI/logging scheduling is external until
     * each board service can guarantee a bounded nonblocking process call. */
    hmi_process(&app.hmi);
    hmi_set_target_superheat(&app.hmi,app.config.target_superheat_k);
    {
        float edited_target;
        if(hmi_take_target_superheat(&app.hmi,&edited_target)) {
            if(arcton_request_parameter(app.hmi.access,app.hmi.menu?app.hmi.selection:0,(uint16_t)app.hmi.target_sh_tenths)==ARCTON_OK) {
                app.hmi.notice=HMI_NOTICE_SAVING;
            } else { app.hmi.notice=HMI_NOTICE_REJECTED; }
        }
    }
    if(app.save.pending && !app.journal_busy) {
        config_save_process(&app.save);
        if(!app.save.pending) {
            if(app.save.status==ARCTON_OK) {
                app.config=app.save.candidate; app.config_ok=true; apply_settings();
                logging_event(FAULT_NONE,0x200U,now);
                app.hmi.notice=HMI_NOTICE_SAVED;
            } else { app.hmi.notice=HMI_NOTICE_STORAGE_ERROR; }
        }
    }
    else { logging_process(); }
    app.view.selection=app.hmi.selection;
    app.view.menu=app.hmi.menu;
    app.view.hmi_screen=(uint8_t)app.hmi.screen;
    app.view.hmi_access=(uint8_t)app.hmi.access;
    app.view.hmi_editing=app.hmi.editing_target_sh;
    app.view.hmi_edit_target_k=(float)app.hmi.target_sh_tenths/10.0F;
    app.view.hmi_notice=app.hmi.notice;
    if(progressed && !app.timing_fault &&
       (uint32_t)(bsp_time_ms()-now)<=10U) { bsp_watchdog_kick(); }
}
