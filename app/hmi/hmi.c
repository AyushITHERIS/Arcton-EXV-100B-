#include "hmi.h"
#include "bsp_api.h"
#include <stddef.h>
#include <string.h>
#include <math.h>

static const char *const titles[]={
    "HOME", "SUPERHEAT", "EXV STATUS", "TRENDS", "ALARMS", "REFRIGERANT",
    "VALVE SETTINGS", "CONTROL", "DIAGNOSTICS", "SYSTEM INFO", "SERVICE"
};

const char *hmi_screen_title(hmi_screen_t screen)
{
    return (unsigned)screen<11U ? titles[(unsigned)screen] : "INVALID SCREEN";
}
void hmi_init(hmi_t *h)
{
    if(h==NULL) { return; }
    memset(h,0,sizeof(*h)); h->screen=HMI_HOME; h->access=ACCESS_OPERATOR;
    h->dirty=true;
}
void hmi_set_access(hmi_t *h,access_t access,uint32_t now)
{
    if(h==NULL || (unsigned)access>(unsigned)ACCESS_FACTORY) { return; }
    if(access<parameters[h->menu?h->selection:0].role) {
        if(h->editing_target_sh || h->target_sh_pending) { h->notice=HMI_NOTICE_LOCKED; }
        h->editing_target_sh=false; h->target_sh_pending=false;
    }
    h->access=access; h->last_activity_ms=now; h->dirty=true;
}
void hmi_set_target_superheat(hmi_t *h,float target_k)
{
    int value;
    if(h==NULL || h->menu || h->editing_target_sh || h->target_sh_pending || !isfinite(target_k)) { return; }
    value=(int)lroundf(target_k*10.0F);
    if(value<10) { value=10; } if(value>300) { value=300; }
    h->target_sh_tenths=(int16_t)value;
}
bool hmi_take_target_superheat(hmi_t *h,float *target_k)
{
    if(h==NULL || target_k==NULL || !h->target_sh_pending) { return false; }
    if(h->access<ACCESS_INSTALLER) { h->target_sh_pending=false; return false; }
    h->target_sh_pending=false;*target_k=(float)h->target_sh_tenths/10.0F;return true;
}
static void button_event(hmi_t *h,uint8_t press,uint32_t now)
{
    unsigned id=h->menu?h->selection:PARAM_TARGET;
    if(h->editing_target_sh) {
        if(press==8U) { h->editing_target_sh=false;h->notice=HMI_NOTICE_CANCELLED; }
        else if(press==1U && h->target_sh_tenths<parameters[id].max) { ++h->target_sh_tenths;h->notice=HMI_NOTICE_EDIT; }
        else if(press==2U && h->target_sh_tenths>parameters[id].min) { --h->target_sh_tenths;h->notice=HMI_NOTICE_EDIT; }
        else if(press==4U) {
            h->editing_target_sh=false;h->target_sh_pending=true;h->notice=HMI_NOTICE_EDIT;
        } else { return; }
    } else if(h->menu) {
        if(press==8U) { h->menu=false; h->selection=0; }
        else if(press==1U || press==2U) {
            h->selection=(uint8_t)((id+(press==1U?PARAM_COUNT-1U:1U))%PARAM_COUNT);
            h->notice=HMI_NOTICE_NONE;
        } else if(press==4U) {
            if(h->access<parameters[id].role) { h->notice=HMI_NOTICE_LOCKED; }
            else { h->editing_target_sh=true; h->target_sh_tenths=(int16_t)h->settings[id]; h->notice=HMI_NOTICE_EDIT; }
        } else { return; }
    } else if(press==4U && h->screen==HMI_SYSTEM) {
        h->menu=true; h->selection=0; h->notice=HMI_NOTICE_NONE;
    } else if(press==8U) { h->screen=HMI_HOME;h->notice=HMI_NOTICE_NONE; }
    else if(press==4U && h->screen==HMI_CONTROL) {
        if(h->access>=ACCESS_INSTALLER) { h->editing_target_sh=true;h->notice=HMI_NOTICE_EDIT; }
        else { h->notice=HMI_NOTICE_LOCKED; }
    }
    else if(press==1U) {
        h->screen=(hmi_screen_t)(((unsigned)h->screen+10U)%11U);
    } else if(press==2U || press==4U) {
        h->screen=(hmi_screen_t)(((unsigned)h->screen+1U)%11U);
    } else { return; } /* Simultaneous button combinations do not issue commands. */
    h->last_activity_ms=now; h->dirty=true;
}
void hmi_input(hmi_t *h,uint8_t buttons,uint32_t now)
{
    uint8_t rising;
    if(h==NULL) { return; }
    /* Expire access before a button can refresh inactivity or commit an edit. */
    if(h->access!=ACCESS_OPERATOR &&
       (uint32_t)(now-h->last_activity_ms)>=60000U) {
        hmi_set_access(h,ACCESS_OPERATOR,now);
    }
    buttons&=15U;
    if(buttons!=h->raw_buttons) {
        h->raw_buttons=buttons; h->changed_ms=now;
    }
    if(buttons!=h->stable_buttons && (uint32_t)(now-h->changed_ms)>=30U) {
        rising=(uint8_t)(buttons & (uint8_t)~h->stable_buttons);
        h->stable_buttons=buttons; h->repeat_ms=now;
        if(buttons==rising) { button_event(h,rising,now); }
    }
    /* Only directional keys repeat. Holding OK cannot confirm multiple commands. */
    if((buttons==1U || buttons==2U) && buttons==h->stable_buttons &&
       (uint32_t)(now-h->changed_ms)>=600U &&
       (uint32_t)(now-h->repeat_ms)>=150U) {
        h->repeat_ms=now; button_event(h,buttons,now);
    }
}
void hmi_process(hmi_t *h)
{
    hmi_input(h,bsp_hmi_buttons_read(),bsp_time_ms());
}
