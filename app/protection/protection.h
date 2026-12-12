#ifndef ARCTON_PROTECTION_H
#define ARCTON_PROTECTION_H
#include "app_types.h"
typedef enum { FAULT_NONE=0, FAULT_SENSOR, FAULT_DRIVER, FAULT_MOP, FAULT_LOP, FAULT_LOW_SH, FAULT_HIGH_SH, FAULT_COMM, FAULT_BACKUP, FAULT_HOMING } fault_t;
typedef struct { fault_t active; bool latched; uint32_t entered_ms; } protection_t;
void protection_init(protection_t *p);
void protection_raise(protection_t *p,fault_t fault,uint32_t now_ms,bool latch);
bool protection_can_recover(const protection_t *p);
void protection_clear(protection_t *p);
#endif
