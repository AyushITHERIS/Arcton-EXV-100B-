#ifndef ARCTON_FLASH_JOURNAL_H
#define ARCTON_FLASH_JOURNAL_H
#include "app_types.h"
#define JOURNAL_RECORD_BYTES 64U
#define JOURNAL_PAYLOAD_BYTES 40U
/* Single-owner storage contract. E_BUSY means operation pending; retry with the
 * SAME arguments until OK/error. OK means operation completed, not just queued.
 * Read/program <=64 bytes. Erase exactly4096. No busy-wait in these callbacks. */
typedef arcton_status_t (*journal_read_fn)(void *,uint32_t,void *,uint32_t);
typedef arcton_status_t (*journal_program_fn)(void *,uint32_t,const void *,uint32_t);
typedef arcton_status_t (*journal_erase_fn)(void *,uint32_t,uint32_t);
typedef struct {
    void *context; journal_read_fn read; journal_program_fn program; journal_erase_fn erase;
    uint32_t base,size;
} journal_storage_t;
typedef struct {
    journal_storage_t storage;
    uint8_t record[64],scratch[64];
    uint32_t cursor,next,newest_index,newest_sequence,committed_sequence;
    uint8_t state;
    bool found,ready,pending;
    arcton_status_t error;
} flash_journal_t;
arcton_status_t flash_journal_init(flash_journal_t *,const journal_storage_t *);
void flash_journal_process(flash_journal_t *);
/* timestamp is UTC seconds, zero means unknown. Payload is serialized by caller.
 * Return OK means accepted into RAM, not durable; wait pending=false,error=OK. */
arcton_status_t flash_journal_append(flash_journal_t *,uint16_t type,uint32_t timestamp,
                                    const void *payload,uint16_t length);
bool flash_journal_record_valid(const uint8_t record[64]);
arcton_status_t journal_csv(const uint8_t record[64],char *out,uint32_t capacity);
#endif
