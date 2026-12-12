#include "hmi_view.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static const char *state_name(controller_state_t s)
{
    static const char *const names[]={"POWER UP","SELF TEST","SETUP REQUIRED",
        "SENSOR CHECK","DRIVER INIT","HOMING","STANDBY","WAIT ENABLE","STARTUP",
        "RUN","PROTECTION","FAULT","SERVICE","EMERGENCY"};
    return (unsigned)s<14U?names[(unsigned)s]:"INVALID STATE";
}
static void value(char out[32],const char *name,float v,const char *unit,bool valid)
{
    if(!valid || !isfinite(v) || fabsf(v)>99999.0F) {
        (void)snprintf(out,32,"%s: --",name);
    } else { (void)snprintf(out,32,"%s: %.2f %s",name,(double)v,unit); }
}
void hmi_build_view(hmi_view_t *v,hmi_screen_t page,const arcton_snapshot_t *s)
{
    if(v==NULL || s==NULL) { return; }
    memset(v,0,sizeof(*v));
    (void)snprintf(v->text[0],32,"ARCTON EXV-100B");
    (void)snprintf(v->text[1],32,"%s",hmi_screen_title(page));
    (void)snprintf(v->text[2],32,"%s",state_name(s->state));
    v->accent=s->alarm_mask!=0U?0xF800U:0x07E0U;
    if(s->menu && s->selection<PARAM_COUNT) {
        unsigned id=s->selection;
        const parameter_t *p=&parameters[id];
        (void)snprintf(v->text[1],32,"PARAMETERS %u/%u",id+1U,(unsigned)PARAM_COUNT);
        (void)snprintf(v->text[3],32,"%s",p->label);
        value(v->text[4],"SAVED",(float)s->settings[id]/p->scale,"",true);
        if(s->hmi_editing) { value(v->text[5],"EDIT",s->hmi_edit_target_k*10/p->scale,"",true); }
        (void)snprintf(v->text[6],32,"%s",p->role==ACCESS_SERVICE?"SERVICE":"INSTALLER");
        const char *notice=s->hmi_notice==HMI_NOTICE_SAVED?"SAVED":
            s->hmi_notice==HMI_NOTICE_STORAGE_ERROR?"STORAGE ERROR":
            s->hmi_notice==HMI_NOTICE_LOCKED?"LOCKED":
            s->hmi_notice==HMI_NOTICE_SAVING?"SAVING":
            s->hmi_notice==HMI_NOTICE_REJECTED?"EDIT REJECTED":"";
        (void)snprintf(v->text[8],32,"%s",notice);
        (void)snprintf(v->text[10],32,"%s",s->hmi_editing?"UP/DOWN CHANGE  OK SAVE":"UP/DOWN SELECT  OK EDIT");
        (void)snprintf(v->text[11],32,"%s",s->hmi_editing?"BACK CANCEL":"BACK EXIT");
        return;
    }
    unsigned temp=s->settings[PARAM_TEMP];
    float gain=temp==1?1.8F:1.0F,offset=temp==1?32.0F:temp==2?273.15F:0;
    const char *unit=temp==1?"F":temp==2?"K":"C";
    bool psi=s->settings[PARAM_PRESSURE]!=0;
    switch(page) {
    case HMI_HOME:
    case HMI_SUPERHEAT:
        value(v->text[3],"SUPERHEAT",s->actual_superheat_k,"K",s->measurement_valid);
        value(v->text[4],"TARGET",s->target_superheat_k,"K",s->policy_valid);
        value(v->text[5],"SUCTION P",s->pressure.value*(psi?14.503774F:1),psi?"PSIA":"BAR A",s->pressure.quality==QUALITY_VALID);
        value(v->text[6],"SUCTION T",s->suction_temperature.value*gain+offset,unit,s->suction_temperature.quality==QUALITY_VALID);
        value(v->text[7],"SAT DEW T",s->saturation_c*gain+offset,unit,s->measurement_valid);
        (void)snprintf(v->text[8],32,"VALVE: %s",s->referenced?"REFERENCED":"UNKNOWN");
        break;
    case HMI_EXV:
        if(s->referenced) { (void)snprintf(v->text[3],32,"EST. STEPS: %ld",(long)s->position_steps); }
        else { (void)snprintf(v->text[3],32,"EST. STEPS: UNKNOWN"); }
        (void)snprintf(v->text[4],32,"OPEN LOOP - NO FEEDBACK");
        (void)snprintf(v->text[5],32,"MOTION STATE: %u",(unsigned)s->motion);
        (void)snprintf(v->text[6],32,"BACKUP REQUEST: %s",s->backup_requested?"YES":"NO");
        break;
    case HMI_ALARMS: {
        static const char *const alarms[]={"MOP","LOP","LOW SUPERHEAT","HIGH SUPERHEAT",
                                          "SENSOR INVALID","DRIVER/EMERGENCY"};
        unsigned i,line=3U;
        for(i=0U;i<6U;++i) {
            if((s->alarm_mask&(1UL<<i))!=0U) { (void)snprintf(v->text[line++],32,"%s",alarms[i]); }
        }
        if(line==3U) { (void)snprintf(v->text[3],32,"NO ACTIVE ALARMS"); }
        break;
    }
    case HMI_DIAGNOSTICS:
        (void)snprintf(v->text[3],32,"MEASUREMENTS: %s",s->measurement_valid?"VALID":"INVALID");
        (void)snprintf(v->text[4],32,"POLICY: %s",s->policy_valid?"LOADED":"MISSING");
        (void)snprintf(v->text[5],32,"TIMING FAULT: %s",s->timing_fault?"YES":"NO");
        break;
    case HMI_CONTROL:
        value(v->text[3],"TARGET",s->target_superheat_k,"K",s->policy_valid);
        if(s->hmi_editing) {
            (void)snprintf(v->text[4],32,"EDIT TARGET SH");
            value(v->text[5],"NEW TARGET",s->hmi_edit_target_k,"K",true);
            (void)snprintf(v->text[6],32,"UP/DOWN: CHANGE 0.1 K");
            (void)snprintf(v->text[7],32,"OK: SAVE  BACK: CANCEL");
        } else if(s->hmi_access<ACCESS_INSTALLER) {
            (void)snprintf(v->text[4],32,"INSTALLER ACCESS REQUIRED");
            (void)snprintf(v->text[5],32,"OK: REQUEST EDIT");
        } else {
            (void)snprintf(v->text[4],32,"OK: EDIT TARGET SH");
            (void)snprintf(v->text[5],32,"EDIT ONLY WHEN NOT RUNNING");
        }
        if(s->hmi_notice==HMI_NOTICE_SAVED) { (void)snprintf(v->text[8],32,"SAVED TO EXTERNAL FLASH"); }
        else if(s->hmi_notice==HMI_NOTICE_SAVING) { (void)snprintf(v->text[8],32,"SAVING SETTINGS..."); }
        else if(s->hmi_notice==HMI_NOTICE_STORAGE_ERROR) { (void)snprintf(v->text[8],32,"SAVE FAILED: STORAGE ERROR"); }
        else if(s->hmi_notice==HMI_NOTICE_REJECTED) { (void)snprintf(v->text[8],32,"REJECTED: STOP MACHINE"); }
        else if(s->hmi_notice==HMI_NOTICE_LOCKED) { (void)snprintf(v->text[8],32,"ACCESS LOCKED"); }
        else if(s->hmi_notice==HMI_NOTICE_CANCELLED) { (void)snprintf(v->text[8],32,"EDIT CANCELLED"); }
        break;
    case HMI_TRENDS:
        (void)snprintf(v->text[3],32,"SH 0-30 K / LAST 60 S");
        value(v->text[4],"TARGET",s->target_superheat_k,"K",s->policy_valid);
        v->count=s->samples>60U?60U:s->samples;
        for(unsigned i=0;i<v->count;++i) {
            int t=s->history[i];
            v->plot[i]=t==INT16_MIN?0U:(uint8_t)(240-(t<0?0:t>300?300:t)/3);
        }
        if(s->policy_valid && s->target_superheat_k>=0 && s->target_superheat_k<=30) {
            v->target=(uint8_t)(240-lroundf(s->target_superheat_k*10/3));
        }
        break;
    case HMI_REFRIGERANT:
        (void)snprintf(v->text[3],32,"PROFILE ID: %u",(unsigned)s->refrigerant_id);
        (void)snprintf(v->text[4],32,"DEW / ABSOLUTE PRESSURE");
        value(v->text[5],"SAT TEMP",s->saturation_c*gain+offset,unit,s->measurement_valid);
        (void)snprintf(v->text[6],32,"%.15s",s->refrigerant_name);
        break;
    case HMI_VALVE:
        (void)snprintf(v->text[3],32,"PROFILE ID: %u",(unsigned)s->valve_id);
        if(s->travel) {
            (void)snprintf(v->text[4],32,"TRAVEL: %u STEPS",(unsigned)s->travel);
            (void)snprintf(v->text[5],32,"HOME LIMIT: %u",(unsigned)s->home_steps);
            (void)snprintf(v->text[6],32,"RATE LIMIT: %lu HZ",(unsigned long)s->step_rate);
            value(v->text[7],"SET CURRENT",s->run_current,"A",true);
        } else { (void)snprintf(v->text[4],32,"NO VALVE PROFILE"); }
        break;
    case HMI_SERVICE:
        (void)snprintf(v->text[3],32,"SETUP: %s",s->commissioned?"READY":"REQUIRED");
        (void)snprintf(v->text[4],32,"DRIVER: %s",s->driver_ready?"READY":"UNAVAILABLE");
        (void)snprintf(v->text[5],32,"INTERLOCK: %s",s->interlock_ok?"OK":"OPEN");
        (void)snprintf(v->text[6],32,"COMPRESSOR: %s",s->compressor?"ON":"OFF");
        (void)snprintf(v->text[7],32,"DROPPED LOGS: %lu",(unsigned long)s->dropped_logs);
        break;
    case HMI_SYSTEM:
        (void)snprintf(v->text[6],32,"OK: PARAMETERS");
        (void)snprintf(v->text[3],32,"DEVELOPMENT CANDIDATE");
        (void)snprintf(v->text[4],32,"NOT PRODUCTION RELEASE");
        break;
    default:
        (void)snprintf(v->text[3],32,"SERVICE NOT CONNECTED");
        (void)snprintf(v->text[4],32,"NO PLACEHOLDER DATA");
        break;
    }
    (void)snprintf(v->text[10],32,"UP/DOWN: PAGE");
    (void)snprintf(v->text[11],32,"BACK: HOME");
}
/* Original compact 5x7 glyphs, column bytes, bit0 at top. ASCII subset.
 * Lowercase maps to uppercase; unknown characters display a visible question. */
static const uint8_t glyphs[38][5]={
 {0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},
 {0x62,0x51,0x49,0x49,0x46},{0x22,0x41,0x49,0x49,0x36},
 {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
 {0x3C,0x4A,0x49,0x49,0x30},{1,0x71,9,5,3},
 {0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1E},
 {0x7E,9,9,9,0x7E},{0x7F,0x49,0x49,0x49,0x36},
 {0x3E,0x41,0x41,0x41,0x22},{0x7F,0x41,0x41,0x22,0x1C},
 {0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},
 {0x3E,0x41,0x49,0x49,0x7A},{0x7F,8,8,8,0x7F},
 {0,0x41,0x7F,0x41,0},{0x20,0x40,0x41,0x3F,1},
 {0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
 {0x7F,2,0x0C,2,0x7F},{0x7F,4,8,0x10,0x7F},
 {0x3E,0x41,0x41,0x41,0x3E},{0x7F,9,9,9,6},
 {0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},
 {0x26,0x49,0x49,0x49,0x32},{1,1,0x7F,1,1},
 {0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},
 {0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,8,0x14,0x63},
 {7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43},
 {2,1,0x51,9,6},{0,0,0,0,0}};
static uint8_t column(char c,unsigned x)
{
    if(c>='a' && c<='z') { c=(char)(c-'a'+'A'); }
    if(c>='0' && c<='9') { return glyphs[c-'0'][x]; }
    if(c>='A' && c<='Z') { return glyphs[10+c-'A'][x]; }
    if(c==' ') { return 0U; }
    if(c=='-') { return 8U; }
    if(c=='.') { return x==2U?0x40U:0U; }
    if(c==':') { return x==2U?0x24U:0U; }
    if(c=='/') { return (uint8_t)(1U<<(5U-x)); }
    return glyphs[36][x];
}
void hmi_view_scanline(const hmi_view_t *v,unsigned y,uint16_t pixels[240])
{
    unsigned x,line,gy;
    if(v==NULL || pixels==NULL) { return; }
    for(x=0U;x<240U;++x) { pixels[x]=0x0841U; }
    if(y>=320U) { return; }
    if(v->count && y>=140U && y<=240U) {
        for(x=0;x<240U;++x) {
            unsigned index=x/4U;
            if(y==v->target && x%8U<4U) { pixels[x]=0xFFFFU; }
            if(index>=60U-v->count && v->plot[index+v->count-60U]==y) { pixels[x]=0x07E0U; }
        }
        return;
    }
    line=y/26U; gy=(y%26U);
    if(line>=HMI_VIEW_LINES || gy<6U || gy>=20U) { return; }
    for(x=6U;x<234U;++x) {
        unsigned cx=(x-6U)/6U,gx=(x-6U)%6U;
        /* Single-width font, double-height. 31 chars fit 186 pixels. */
        if(cx>=31U || gx==5U || v->text[line][cx]=='\0') { continue; }
        if((column(v->text[line][cx],gx)&(1U<<((gy-6U)/2U)))!=0U) {
            pixels[x]=line==2U?v->accent:(line==0U?0x05FFU:0xFFFFU);
        }
    }
}
