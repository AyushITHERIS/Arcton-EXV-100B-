#ifndef ARCTON_APP_H
#define ARCTON_APP_H
#include "profiles.h"
#include "controller_sequence.h"
#include "threshold_protection.h"
#include "superheat.h"
#include "exv_motion.h"
#include "hmi.h"
/* All limits are explicit commissioning data, not hidden refrigeration defaults.
 * Rules order: MOP (bar abs), LOP (bar abs), LowSH (K), HighSH (K). */
typedef struct {
    sh_tuning_t tuning;
    protection_rule_t rules[4];
    int32_t safe_steps;
    bool profiles_qualified;
} arcton_policy_t;
/* Main-loop publication, not an ISR API. Timestamp must come from board scan.
 * No true defaults. Local acknowledgement must be a one-shot authenticated event.
 * Board must execute driver-init requests asynchronously, then publish readiness. */
typedef struct {
    uint32_t acquired_ms;
    bool self_test_ok, commissioned, driver_ready, driver_fault;
    bool run_enable, compressor_running, interlock_ok, emergency, acknowledge;
} arcton_board_t;
typedef struct {
    controller_state_t state;
    exv_state_t motion;
    measurement_t pressure, suction_temperature;
    float saturation_c, actual_superheat_k, target_superheat_k;
    int32_t position_steps;
    uint32_t alarm_mask;
    uint32_t dropped_logs, step_rate;
    uint16_t valve_id, refrigerant_id, travel, home_steps;
    float run_current;
    bool compressor, commissioned, driver_ready, interlock_ok;
    int16_t history[60]; /* tenths of a kelvin, INT16_MIN marks a gap */
    uint8_t samples;
    uint8_t hmi_screen;
    uint16_t settings[PARAM_COUNT];
    bool menu;
    uint8_t selection;
    char refrigerant_name[16];
    uint8_t hmi_access;
    bool hmi_editing;
    float hmi_edit_target_k;
    hmi_notice_t hmi_notice;
    bool measurement_valid, referenced, driver_init_requested;
    bool backup_requested, timing_fault, policy_valid;
} arcton_snapshot_t;
void arcton_app_init(const refrigerant_profile_t *refrigerant,const valve_profile_t *valve);
arcton_status_t arcton_app_set_policy(const arcton_policy_t *policy);
void arcton_app_publish_board(const arcton_board_t *board);
void arcton_app_snapshot(arcton_snapshot_t *snapshot);
/** Authentication service only. UI buttons never raise this access tier. */
void arcton_app_set_hmi_access(access_t access);
void arcton_app_process(void);
arcton_status_t arcton_request_target(access_t access,uint16_t tenths);
arcton_status_t arcton_request_parameter(access_t access,unsigned id,uint16_t raw);
/* Local authenticated service only. Explicitly confirm each bounded jog. */
arcton_status_t arcton_service_jog(int32_t target,bool confirmed);
void arcton_service_stop(void);
arcton_status_t arcton_history_mount(uint32_t base,uint32_t size,uint32_t (*utc)(void));
#endif
