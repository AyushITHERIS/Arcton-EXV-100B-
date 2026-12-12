#ifndef ARCTON_BSP_API_H
#define ARCTON_BSP_API_H

/* Narrow board contract. Implement this header in the STM32/CubeMX layer. */
#include <stdbool.h>
#include <stdint.h>
#include "app_types.h"

typedef struct { uint16_t year; uint8_t month, day, hour, minute, second; } bsp_rtc_t;
typedef enum { BSP_SENSOR_SUCTION_PRESSURE, BSP_SENSOR_DISCHARGE_PRESSURE,
               BSP_SENSOR_SUCTION_RTD, BSP_SENSOR_LIQUID_RTD, BSP_SENSOR_DISCHARGE_RTD,
               BSP_SENSOR_BOARD_TEMPERATURE, BSP_SENSOR_COUNT } bsp_sensor_id_t;
typedef enum { BSP_DI_COMPRESSOR, BSP_DI_REMOTE_ENABLE, BSP_DI_EXTERNAL_FAULT,
               BSP_DI_HP_LP_INTERLOCK, BSP_DI_BACKUP_STATUS, BSP_DI_SERVICE, BSP_DI_SPARE_1,
               BSP_DI_SPARE_2 } bsp_di_id_t;
typedef enum { BSP_DO_STATUS_LED, BSP_DO_FAULT_LED, BSP_DO_COMM_LED,
               BSP_DO_BACKUP_TRIGGER, BSP_DO_SPARE_1, BSP_DO_SPARE_2 } bsp_do_id_t;

uint32_t bsp_time_ms(void);
bool bsp_rtc_get(bsp_rtc_t *time);
bool bsp_sensor_read_engineering(bsp_sensor_id_t id, float *value);
/** Nonblocking coherent snapshot: timestamp of acquisition completion, never
 * poll time. Same timestamp means same sample. False on fault or no sample.
 * Units: bar absolute / degrees C. BSP invalidates cached data on a fault. */
bool bsp_sensor_sample(bsp_sensor_id_t id, float *value, uint32_t *acquired_ms);
bool bsp_sensor_is_present(bsp_sensor_id_t id);
void bsp_exv_set_enable(bool enable);
void bsp_exv_set_direction(bool opening);
bool bsp_exv_step_start(uint32_t pulses, uint32_t rate_hz);
bool bsp_exv_is_busy(void);
/** True only after all requested pulses completed without abort. */
bool bsp_exv_completed_successfully(void);
/** Immediately stop pulses; application invalidates its position reference. */
void bsp_exv_abort(void);
bool bsp_tmc_pdn_uart_write(const uint8_t *data, uint16_t length);
bool bsp_tmc_pdn_uart_read(uint8_t *data, uint16_t length, uint32_t timeout_ms);
bool bsp_tmc_get_diag(void);
bool bsp_di_read(bsp_di_id_t input);
void bsp_do_set(bsp_do_id_t output, bool value);
bool bsp_flash_read(uint32_t address, void *data, uint32_t length);
bool bsp_flash_write(uint32_t address, const void *data, uint32_t length);
bool bsp_flash_erase(uint32_t address, uint32_t length);
/* Bounded retry operations; keep the same arguments while E_BUSY. Single owner.
 * Never interleave synchronous Flash access or logging until completion. */
arcton_status_t bsp_flash_read_step(uint32_t address, void *data, uint32_t length);
arcton_status_t bsp_flash_write_step(uint32_t address, const void *data, uint32_t length);
arcton_status_t bsp_flash_erase_step(uint32_t address, uint32_t length);
void bsp_modbus_process(void);
void bsp_usb_service_process(void);
uint8_t bsp_hmi_buttons_read(void);
void bsp_hmi_display_begin(void);
void bsp_hmi_display_end(void);
void bsp_watchdog_kick(void);
#endif
