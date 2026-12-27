/* The pen tablets' decoding, on the computer. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../source/libinput_tablet.h"

static int bad;
#define CHECK(x)                                                                                                       \
    do {                                                                                                               \
        if (!(x)) bad++, printf("FAILED line %d: %s\n", __LINE__, #x);                                                 \
    } while (0)

/* A pen as HID describes it: report 7, tip, barrel, eraser, in range, 16-bit X (0..15200), Y (0..9500), pressure
 * (0..2047) */
static const uint8_t PEN[] = {0x05, 0x0D, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x07, 0x09, 0x20, 0xA1, 0x00, 0x15,
                              0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x04, 0x09, 0x42, 0x09, 0x44, 0x09, 0x45,
                              0x09, 0x32, 0x81, 0x02, 0x95, 0x04, 0x81, 0x03, 0x05, 0x01, 0x75, 0x10, 0x95,
                              0x01, 0x09, 0x30, 0x26, 0x60, 0x3B, 0x81, 0x02, 0x09, 0x31, 0x26, 0x1C, 0x25,
                              0x81, 0x02, 0x05, 0x0D, 0x09, 0x30, 0x26, 0xFF, 0x07, 0x81, 0x02, 0xC0, 0xC0};

int main(void)
{
    tb_sample s;
    tb_info i;
    int x, y;
    uint8_t u[UDRAW_REPORT] = {0};
    memset(&i, 0, sizeof(i));
    i.max_x = 1919, i.max_y = 1079, i.max_pressure = UDRAW_PRESS_MAX;
    CHECK(!inpw_udraw_report(u, 26, &s));
    CHECK(inpw_udraw_report(u, sizeof(u), &s) && !s.in_range && !s.buttons);
    u[0] = 2, u[11] = 0x40, u[13] = 255, u[15] = 3, u[17] = 0xC0, u[16] = 2, u[18] = 0x1C;
    CHECK(inpw_udraw_report(u, sizeof(u), &s) && s.in_range && s.buttons == TB_BUTTON_TIP && !s.finger && s.pad == 2);
    inpw_tablet_finish(&i, &s);
    CHECK(s.x == 960 && s.y == 540 && fabsf(s.pressure - 1) < 0.001f && fabsf(s.nx - 0.5f) < 0.01f);
    inpw_tablet_fit(&i, &s, 576, 304, &x, &y);
    CHECK(x >= 285 && x <= 291 && y >= 149 && y <= 155);
    u[13] = 100; /* the pen over the tablet, not on it */
    CHECK(inpw_udraw_report(u, sizeof(u), &s) && s.in_range && !s.buttons && !s.raw_pressure);
    u[11] = 0x80;
    CHECK(inpw_udraw_report(u, sizeof(u), &s) && s.finger && s.buttons == TB_BUTTON_TIP);
    u[15] = u[16] = 0x0F, u[17] = u[18] = 0xFF;
    CHECK(inpw_udraw_report(u, sizeof(u), &s) && !s.in_range && !s.buttons);

    static hidp_desc d;
    hidp_pen p;
    CHECK(hidp_parse(PEN, sizeof(PEN), &d) && hidp_find_pen(&d, &p) && p.report_id == 7);
    memset(&i, 0, sizeof(i));
    inpw_pen_info(&p, &i);
    CHECK(i.max_x == 15200 && i.max_y == 9500 && i.max_pressure == 2047 && i.has_eraser);
    uint8_t r[8] = {7, 0x09, 0xB0, 0x1D, 0x8E, 0x12, 0x00, 0x04}; /* tip + in range at 7600, 4750, pressure 1024 */
    memset(&s, 0, sizeof(s));
    CHECK(inpw_pen_report(&d, &p, r, sizeof(r), &s) && s.x == 7600 && s.y == 4750 && s.raw_pressure == 1024);
    CHECK(s.in_range && s.buttons == TB_BUTTON_TIP && !s.eraser);
    r[1] = 0x0C;
    CHECK(inpw_pen_report(&d, &p, r, sizeof(r), &s) && s.eraser && (s.buttons & TB_BUTTON_TIP));
    r[1] = 0x01;
    CHECK(inpw_pen_report(&d, &p, r, sizeof(r), &s) && !s.in_range && !s.buttons);
    r[0] = 3;
    CHECK(!inpw_pen_report(&d, &p, r, sizeof(r), &s));

    printf(bad ? "%d failed\n" : "tablet_test: all passed\n", bad);
    return bad != 0;
}
