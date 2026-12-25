#ifndef LIBINPUT_TABLET_INTERNAL_H
#define LIBINPUT_TABLET_INTERNAL_H
#include "input_tablet.h"
#include "libinput_hidparse.h"

#define UDRAW_VID       0x20D6
#define UDRAW_PID       0xCB17
#define UDRAW_REPORT    27
#define UDRAW_PRESS_MIN 113
#define UDRAW_PRESS_MAX (255 - UDRAW_PRESS_MIN)

bool inpw_udraw_report(const uint8_t *r, uint32_t len, tb_sample *s);
/* s holds the last sample on the way in: a report may only bring the tablet's buttons. False: nothing for us in it. */
bool inpw_pen_report(const hidp_desc *d, const hidp_pen *pen, const uint8_t *r, uint32_t len, tb_sample *s);
void inpw_pen_info(const hidp_pen *pen, tb_info *info);
void inpw_tablet_finish(const tb_info *info, tb_sample *s); /* limits, nx, ny, pressure */
void inpw_tablet_fit(const tb_info *info, const tb_sample *s, int w, int h, int *x, int *y);
#endif
