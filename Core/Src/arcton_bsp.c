#include "arcton_board_port.h"
#include "app.h"
#include "bsp_api.h"
#include "gpio.h"
#include "iwdg.h"
#include "rtc.h"
#include "spi.h"
#include "tim.h"
#include "usart.h"
#include "usb_host.h"
#include "w25q128_driver.h"
#include <stddef.h>
#include <string.h>

/* Proposed firmware-first pin contract. Commissioning remains false and no
 * motion is permitted until the PCB map, polarities and profiles are reviewed. */
static volatile uint32_t step_remaining;
static volatile bool step_success;
static measurement_t sensor_cache[BSP_SENSOR_COUNT];
static w25q128_t config_flash;

uint32_t bsp_time_ms(void) { return HAL_GetTick(); }

bool bsp_rtc_get(bsp_rtc_t *out)
{
  RTC_TimeTypeDef t; RTC_DateTypeDef d;
  if (out == NULL || HAL_RTC_GetTime(&hrtc,&t,RTC_FORMAT_BIN) != HAL_OK ||
      HAL_RTC_GetDate(&hrtc,&d,RTC_FORMAT_BIN) != HAL_OK) { return false; }
  if (d.Year == 0U || d.Month == 0U || d.Date == 0U) { return false; }
  out->year=(uint16_t)(2000U+d.Year); out->month=d.Month; out->day=d.Date;
  out->hour=t.Hours; out->minute=t.Minutes; out->second=t.Seconds; return true;
}

bool bsp_sensor_read_engineering(bsp_sensor_id_t id,float *value)
{
  uint32_t acquired;
  return bsp_sensor_sample(id,value,&acquired);
}
bool bsp_sensor_sample(bsp_sensor_id_t id,float *value,uint32_t *acquired)
{
  if ((unsigned)id>=BSP_SENSOR_COUNT || value==NULL || acquired==NULL ||
      sensor_cache[id].quality!=QUALITY_VALID) { return false; }
  *value=sensor_cache[id].value; *acquired=sensor_cache[id].updated_ms; return true;
}
bool bsp_sensor_is_present(bsp_sensor_id_t id)
{
  /* Pressure and suction RTD hardware are allocated, but remain invalid until
   * calibrated ADC/MAX31865 acquisition is bound by arcton_board_port_process. */
  return id==BSP_SENSOR_SUCTION_PRESSURE || id==BSP_SENSOR_SUCTION_RTD;
}

void bsp_exv_set_enable(bool enable)
{ HAL_GPIO_WritePin(TMC_EN_GPIO_Port,TMC_EN_Pin,enable?GPIO_PIN_RESET:GPIO_PIN_SET); }
void bsp_exv_set_direction(bool opening)
{ HAL_GPIO_WritePin(TMC_DIR_GPIO_Port,TMC_DIR_Pin,opening?GPIO_PIN_SET:GPIO_PIN_RESET); }
bool bsp_exv_step_start(uint32_t pulses,uint32_t rate)
{
  uint32_t ticks;
  if (pulses==0U || rate==0U || rate>1000U || step_remaining!=0U) { return false; }
  ticks=(1000000U+rate/2U)/rate;
  if (ticks<2U || ticks>65536U) { return false; }
  step_success=false; step_remaining=pulses;
  __HAL_TIM_DISABLE(&htim3); __HAL_TIM_SET_COUNTER(&htim3,0U);
  __HAL_TIM_SET_AUTORELOAD(&htim3,ticks-1U);
  __HAL_TIM_SET_COMPARE(&htim3,TIM_CHANNEL_1,ticks/2U);
  __HAL_TIM_CLEAR_FLAG(&htim3,TIM_FLAG_CC1|TIM_FLAG_UPDATE);
  if (HAL_TIM_PWM_Start_IT(&htim3,TIM_CHANNEL_1)!=HAL_OK) {
    step_remaining=0U; return false;
  }
  return true;
}
bool bsp_exv_is_busy(void) { return step_remaining!=0U; }
bool bsp_exv_completed_successfully(void) { return step_success && step_remaining==0U; }
void bsp_exv_abort(void)
{
  (void)HAL_TIM_PWM_Stop_IT(&htim3,TIM_CHANNEL_1);
  step_remaining=0U; step_success=false;
}
void HAL_TIM_PWM_PulseFinishedCallback(TIM_HandleTypeDef *timer)
{
  if (timer->Instance==TIM3 && step_remaining!=0U) {
    if (--step_remaining==0U) {
      (void)HAL_TIM_PWM_Stop_IT(&htim3,TIM_CHANNEL_1); step_success=true;
    }
  }
}

bool bsp_tmc_pdn_uart_write(const uint8_t *data,uint16_t length)
{ return data!=NULL && length!=0U && HAL_UART_Transmit(&huart3,(uint8_t *)data,length,20U)==HAL_OK; }
bool bsp_tmc_pdn_uart_read(uint8_t *data,uint16_t length,uint32_t timeout)
{ return data!=NULL && length!=0U && HAL_UART_Receive(&huart3,data,length,timeout)==HAL_OK; }
bool bsp_tmc_get_diag(void)
{ return HAL_GPIO_ReadPin(TMC_DIAG_GPIO_Port,TMC_DIAG_Pin)==GPIO_PIN_SET; }

bool bsp_di_read(bsp_di_id_t input)
{
  GPIO_TypeDef *port; uint16_t pin;
  switch (input) {
  case BSP_DI_COMPRESSOR: port=DI_COMPRESSOR_GPIO_Port;pin=DI_COMPRESSOR_Pin;break;
  case BSP_DI_REMOTE_ENABLE: port=DI_REMOTE_ENABLE_GPIO_Port;pin=DI_REMOTE_ENABLE_Pin;break;
  case BSP_DI_EXTERNAL_FAULT: port=DI_EXTERNAL_FAULT_GPIO_Port;pin=DI_EXTERNAL_FAULT_Pin;break;
  case BSP_DI_HP_LP_INTERLOCK: port=DI_HP_LP_INTERLOCK_GPIO_Port;pin=DI_HP_LP_INTERLOCK_Pin;break;
  case BSP_DI_BACKUP_STATUS: port=DI_BACKUP_STATUS_GPIO_Port;pin=DI_BACKUP_STATUS_Pin;break;
  case BSP_DI_SERVICE: port=DI_SERVICE_GPIO_Port;pin=DI_SERVICE_Pin;break;
  case BSP_DI_SPARE_1: port=DI_SPARE_1_GPIO_Port;pin=DI_SPARE_1_Pin;break;
  case BSP_DI_SPARE_2: port=DI_SPARE_2_GPIO_Port;pin=DI_SPARE_2_Pin;break;
  default: return false;
  }
  return HAL_GPIO_ReadPin(port,pin)==GPIO_PIN_SET;
}
void bsp_do_set(bsp_do_id_t output,bool value)
{
  GPIO_TypeDef *port; uint16_t pin;
  switch (output) {
  case BSP_DO_STATUS_LED: port=DO_STATUS_LED_GPIO_Port;pin=DO_STATUS_LED_Pin;break;
  case BSP_DO_FAULT_LED: port=DO_FAULT_LED_GPIO_Port;pin=DO_FAULT_LED_Pin;break;
  case BSP_DO_COMM_LED: port=DO_COMM_LED_GPIO_Port;pin=DO_COMM_LED_Pin;break;
  case BSP_DO_BACKUP_TRIGGER: port=DO_BACKUP_TRIGGER_GPIO_Port;pin=DO_BACKUP_TRIGGER_Pin;break;
  case BSP_DO_SPARE_1: port=DO_SPARE_1_GPIO_Port;pin=DO_SPARE_1_Pin;break;
  case BSP_DO_SPARE_2: port=DO_SPARE_2_GPIO_Port;pin=DO_SPARE_2_Pin;break;
  default: return;
  }
  HAL_GPIO_WritePin(port,pin,value?GPIO_PIN_SET:GPIO_PIN_RESET);
}

static bool flash_select(bool active)
{
  HAL_GPIO_WritePin(FLASH_CS_GPIO_Port,FLASH_CS_Pin,active?GPIO_PIN_RESET:GPIO_PIN_SET);
  return true;
}
static arcton_status_t config_flash_transfer(void *context,const uint8_t *tx,
                                            uint8_t *rx,size_t length)
{
  HAL_StatusTypeDef result;
  (void)context;
  if(length==0U || length>260U) { return ARCTON_E_INVALID; }
  (void)flash_select(true);
  /* One short full-duplex transaction; erase/program completion is polled
   * by the existing NOR state machine on subsequent main-loop iterations. */
  result=HAL_SPI_TransmitReceive(&hspi2,(uint8_t *)tx,rx,(uint16_t)length,1U);
  (void)flash_select(false);
  return result==HAL_OK?ARCTON_OK:ARCTON_E_IO;
}
arcton_status_t bsp_flash_read_step(uint32_t a,void *data,uint32_t n)
{ return w25q128_read(&config_flash,a,data,n); }
arcton_status_t bsp_flash_write_step(uint32_t a,const void *data,uint32_t n)
{ return w25q128_program(&config_flash,a,data,n); }
arcton_status_t bsp_flash_erase_step(uint32_t a,uint32_t n)
{ return w25q128_erase(&config_flash,a,n); }
static bool flash_command(const uint8_t *tx,uint16_t tx_len,uint8_t *rx,uint16_t rx_len)
{
  bool ok; uint8_t dummy=0xFFU;
  (void)flash_select(true);
  ok=HAL_SPI_Transmit(&hspi2,(uint8_t *)tx,tx_len,50U)==HAL_OK;
  while (ok && rx_len--!=0U) { ok=HAL_SPI_TransmitReceive(&hspi2,&dummy,rx++,1U,50U)==HAL_OK; }
  (void)flash_select(false); return ok;
}
static bool flash_ready(uint32_t timeout)
{
  uint32_t start=HAL_GetTick(); uint8_t command=5U,status;
  do {
    if (!flash_command(&command,1U,&status,1U)) { return false; }
    if ((status&1U)==0U) { return true; }
  } while ((uint32_t)(HAL_GetTick()-start)<timeout);
  return false;
}
static bool flash_write_enable(void)
{
  const uint8_t command=6U; uint8_t read=5U,status;
  return flash_command(&command,1U,NULL,0U) && flash_command(&read,1U,&status,1U) &&
         (status&2U)!=0U;
}
bool bsp_flash_read(uint32_t address,void *data,uint32_t length)
{
  uint8_t command[4]={3U,(uint8_t)(address>>16U),(uint8_t)(address>>8U),(uint8_t)address};
  if (data==NULL || length==0U || address>=0x1000000UL || length>0x1000000UL-address ||
      length>65535U) { return false; }
  return flash_ready(100U) && flash_command(command,4U,data,(uint16_t)length);
}
bool bsp_flash_write(uint32_t address,const void *data,uint32_t length)
{
  uint8_t command[260];
  if (data==NULL || length==0U || length>256U || address%256U+length>256U ||
      address>=0x1000000UL || length>0x1000000UL-address) { return false; }
  command[0]=2U; command[1]=(uint8_t)(address>>16U);command[2]=(uint8_t)(address>>8U);
  command[3]=(uint8_t)address;memcpy(command+4,data,length);
  return flash_ready(100U) && flash_write_enable() &&
         flash_command(command,(uint16_t)(length+4U),NULL,0U) && flash_ready(100U);
}
bool bsp_flash_erase(uint32_t address,uint32_t length)
{
  uint8_t command[4]={0x20U,(uint8_t)(address>>16U),(uint8_t)(address>>8U),(uint8_t)address};
  return length==4096U && address%4096U==0U && address<0x1000000UL &&
         flash_ready(100U) && flash_write_enable() && flash_command(command,4U,NULL,0U) &&
         flash_ready(1000U);
}

void bsp_modbus_process(void) { }
void bsp_usb_service_process(void) { MX_USB_HOST_Process(); }
uint8_t bsp_hmi_buttons_read(void)
{
  uint8_t b=0U;
  if (HAL_GPIO_ReadPin(BTN_UP_GPIO_Port,BTN_UP_Pin)==GPIO_PIN_RESET) { b|=1U; }
  if (HAL_GPIO_ReadPin(BTN_DOWN_GPIO_Port,BTN_DOWN_Pin)==GPIO_PIN_RESET) { b|=2U; }
  if (HAL_GPIO_ReadPin(BTN_OK_GPIO_Port,BTN_OK_Pin)==GPIO_PIN_RESET) { b|=4U; }
  if (HAL_GPIO_ReadPin(BTN_BACK_GPIO_Port,BTN_BACK_Pin)==GPIO_PIN_RESET) { b|=8U; }
  return b;
}
void bsp_hmi_display_begin(void) { }
void bsp_hmi_display_end(void) { }
void bsp_watchdog_kick(void) { (void)HAL_IWDG_Refresh(&hiwdg); }

void arcton_board_port_init(void)
{
  memset(sensor_cache,0,sizeof(sensor_cache)); bsp_exv_abort(); bsp_exv_set_enable(false);
  (void)w25q128_init(&config_flash,NULL,config_flash_transfer,bsp_time_ms);
  /* No released profiles are compiled in. This makes RUN impossible by design. */
  arcton_app_init(NULL,NULL);
}
void arcton_board_port_process(void)
{
  arcton_board_t board={0};
  bool external_fault,interlock;
  /* USB host state machine must be serviced continuously outside the 10 ms
   * control cadence. Its file-transfer policy remains commissioning-locked. */
  MX_USB_HOST_Process();
  board.acquired_ms=HAL_GetTick();
  board.run_enable=bsp_di_read(BSP_DI_REMOTE_ENABLE);
  board.compressor_running=bsp_di_read(BSP_DI_COMPRESSOR);
  external_fault=bsp_di_read(BSP_DI_EXTERNAL_FAULT);
  interlock=bsp_di_read(BSP_DI_HP_LP_INTERLOCK);
  board.self_test_ok=false; board.commissioned=false; board.driver_ready=false;
  board.interlock_ok=interlock && !external_fault;
  board.emergency=external_fault || !interlock;
  arcton_app_publish_board(&board); arcton_app_process();
}
