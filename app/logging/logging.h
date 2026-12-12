#ifndef ARCTON_LOGGING_H
#define ARCTON_LOGGING_H
#include "protection.h"
#include "flash_journal.h"
typedef struct { uint32_t timestamp_ms; fault_t fault; uint16_t detail; } event_log_t;
void logging_event(fault_t fault,uint16_t detail,uint32_t now_ms);
void logging_process(void);
void logging_init(void);
/* Attach a mounted/mounting journal and optional valid-UTC provider. */
void logging_attach(flash_journal_t *journal,uint32_t (*utc_seconds)(void));
/* Nonblocking copy into bounded RAM queue. Caller serializes payload explicitly.
 * Type1 reserved for events, type2/3 for base/optional trend records. */
arcton_status_t logging_enqueue(uint16_t type,const void *payload,uint16_t length);
uint32_t logging_dropped(void);
#endif
