#ifndef ARCTON_HMI_H
#define ARCTON_HMI_H
#include "app_types.h"
#include "config.h"
typedef enum { HMI_HOME,HMI_SUPERHEAT,HMI_EXV,HMI_TRENDS,HMI_ALARMS,HMI_REFRIGERANT,HMI_VALVE,HMI_CONTROL,HMI_DIAGNOSTICS,HMI_SYSTEM,HMI_SERVICE } hmi_screen_t;
typedef enum { HMI_NOTICE_NONE, HMI_NOTICE_LOCKED, HMI_NOTICE_EDIT, HMI_NOTICE_SAVED,
               HMI_NOTICE_CANCELLED, HMI_NOTICE_REJECTED,
               HMI_NOTICE_SAVING, HMI_NOTICE_STORAGE_ERROR } hmi_notice_t;
typedef struct {
    hmi_screen_t screen;
    uint8_t selection;
    bool menu;
    uint16_t settings[PARAM_COUNT];
    access_t access;
    uint8_t raw_buttons, stable_buttons;
    uint32_t changed_ms, last_activity_ms, repeat_ms;
    int16_t target_sh_tenths;
    bool editing_target_sh, target_sh_pending;
    hmi_notice_t notice;
    bool dirty;
} hmi_t;
void hmi_init(hmi_t *h);void hmi_process(hmi_t *h);
/** Portable input processing; button bits: UP=1 DOWN=2 OK=4 BACK=8. */
void hmi_input(hmi_t *h,uint8_t buttons,uint32_t now);
/** Access is granted only by the authentication service, never by button navigation. */
void hmi_set_access(hmi_t *h,access_t access,uint32_t now);
void hmi_set_target_superheat(hmi_t *h,float target_k);
/** Returns one accepted edit request. The application owns validation and persistence. */
bool hmi_take_target_superheat(hmi_t *h,float *target_k);
const char *hmi_screen_title(hmi_screen_t screen);
#endif
