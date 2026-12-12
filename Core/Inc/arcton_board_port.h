#ifndef ARCTON_BOARD_PORT_H
#define ARCTON_BOARD_PORT_H
/* Hardware integration remains deliberately commissioning-locked until the
 * missing machine I/O pins and calibrated profiles are supplied. */
void arcton_board_port_init(void);
void arcton_board_port_process(void);
#endif
