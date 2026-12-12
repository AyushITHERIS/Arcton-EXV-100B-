#include "protection.h"
void protection_init(protection_t *p){p->active=FAULT_NONE;p->latched=false;p->entered_ms=0U;}
void protection_raise(protection_t *p,fault_t f,uint32_t now,bool latch){if((p->active==FAULT_NONE)||(f>p->active)){p->active=f;p->entered_ms=now;}p->latched=p->latched||latch;}
bool protection_can_recover(const protection_t *p){return (p->active==FAULT_NONE)||(!p->latched);}
void protection_clear(protection_t *p){if(!p->latched)p->active=FAULT_NONE;}
