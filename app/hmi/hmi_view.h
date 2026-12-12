#ifndef ARCTON_HMI_VIEW_H
#define ARCTON_HMI_VIEW_H
#include "app.h"
#include "hmi.h"
#define HMI_VIEW_LINES 12U
typedef struct { char text[HMI_VIEW_LINES][32]; uint16_t accent; uint8_t plot[60],count,target; } hmi_view_t;
/* Immutable snapshot to presentation; invalid readings never rendered as zero.
 * The UI does not infer actual valve feedback or measured driver current. */
void hmi_build_view(hmi_view_t *,hmi_screen_t,const arcton_snapshot_t *);
/* Render one RGB565 scanline, 240 pixels. No framebuffer/heap required. */
void hmi_view_scanline(const hmi_view_t *,unsigned y,uint16_t pixels[240]);
#endif
