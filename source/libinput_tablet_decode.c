/* Pen tablet reports into tb_sample: no system calls, so tests/tablet_test.c runs it on the computer. */
#include <string.h>

#include "libinput_tablet.h"

/* The uDraw GameTablet for the PS3: a fixed 27-byte report, after the Linux kernel's hid-udraw-ps3 driver
 * (Bastien Nocera, GPL-2.0) for the layout: what touches it at 11, pressure at 13, X at 15 / 17 and Y at 16 / 18. */
bool inpw_udraw_report(const uint8_t *r, uint32_t len, tb_sample *s)
{
    if (len != UDRAW_REPORT) return false;
    memset(s, 0, sizeof(*s));
    s->pad = (uint16_t)((r[0] & 0x0F) | (r[1] & 0x13) << 4); /* square, cross, circle, triangle; select, start, PS */
    if (r[11] == 0x00) return true;                          /* nothing touches it: no position either */
    if (r[11] == 0x40) {
        int level = r[13] - UDRAW_PRESS_MIN;
        s->raw_pressure = level > 0 ? (uint32_t)level : 0;
        if (level > 0) s->buttons = TB_BUTTON_TIP;
    } else { /* one finger (0x80) or two */
        s->finger = true;
        s->raw_pressure = UDRAW_PRESS_MAX / 2;
        s->buttons = TB_BUTTON_TIP;
    }
    s->in_range = r[15] != 0x0F && r[16] != 0x0F;
    if (!s->in_range) {
        s->buttons = 0;
        s->raw_pressure = 0;
        return true;
    }
    s->x = r[15] * 256 + r[17];
    s->y = r[16] * 256 + r[18];
    return true;
}

static int32_t get(const hidp_field *f, const uint8_t *data, uint32_t len)
{
    return f ? hidp_get(f, data, len) : 0;
}

bool inpw_pen_report(const hidp_desc *d, const hidp_pen *pen, const uint8_t *r, uint32_t len, tb_sample *s)
{
    if (!len) return false;
    uint8_t id = d->uses_ids ? r[0] : 0;
    const uint8_t *data = d->uses_ids ? r + 1 : r;
    uint32_t n = d->uses_ids ? len - 1 : len;
    bool used = false;
    for (int i = 0; i < pen->npad; i++) {
        const hidp_field *f = pen->pad[i];
        if (f->report_id != id) continue;
        used = true;
        s->pad = (uint16_t)(hidp_get(f, data, n) ? s->pad | 1u << i : s->pad & ~(1u << i));
    }
    if (id != pen->report_id) return used;
    if (pen->valid && !hidp_get(pen->valid, data, n)) return false;
    s->x = get(pen->x, data, n) - pen->x->logical_min;
    s->y = get(pen->y, data, n) - pen->y->logical_min;
    s->raw_pressure = (uint32_t)get(pen->pressure, data, n);
    s->in_range = pen->in_range ? get(pen->in_range, data, n) != 0 : true;
    s->eraser = get(pen->eraser, data, n) || get(pen->invert, data, n);
    s->finger = false;
    s->buttons = 0;
    if (!s->in_range) {
        s->raw_pressure = 0;
        return true;
    }
    if (pen->tip ? get(pen->tip, data, n) || get(pen->eraser, data, n) : s->raw_pressure > 0)
        s->buttons |= TB_BUTTON_TIP;
    if (get(pen->barrel, data, n)) s->buttons |= TB_BUTTON_BARREL;
    if (get(pen->barrel2, data, n)) s->buttons |= TB_BUTTON_BARREL2;
    return true;
}

void inpw_pen_info(const hidp_pen *pen, tb_info *info)
{
    info->max_x = pen->x->logical_max - pen->x->logical_min;
    info->max_y = pen->y->logical_max - pen->y->logical_min;
    info->max_pressure = pen->pressure ? (uint32_t)pen->pressure->logical_max : 1;
    info->has_eraser = pen->eraser || pen->invert;
}

void inpw_tablet_finish(const tb_info *info, tb_sample *s)
{
    if (s->x < 0) s->x = 0;
    if (s->y < 0) s->y = 0;
    if (s->x > info->max_x) s->x = info->max_x;
    if (s->y > info->max_y) s->y = info->max_y;
    if (s->raw_pressure > info->max_pressure) s->raw_pressure = info->max_pressure;
    s->nx = info->max_x > 0 ? (float)s->x / (float)info->max_x : 0;
    s->ny = info->max_y > 0 ? (float)s->y / (float)info->max_y : 0;
    s->pressure = info->max_pressure ? (float)s->raw_pressure / (float)info->max_pressure : 0;
}

void inpw_tablet_fit(const tb_info *info, const tb_sample *s, int w, int h, int *x, int *y)
{
    *x = *y = 0;
    if (info->max_x <= 0 || info->max_y <= 0) return;
    float aspect = (float)info->max_x / (float)info->max_y, aw = (float)w, ah = (float)w / aspect;
    if (ah > (float)h) {
        ah = (float)h;
        aw = ah * aspect;
    }
    *x = (int)(((float)w - aw) / 2 + s->nx * (aw - 1));
    *y = (int)(((float)h - ah) / 2 + s->ny * (ah - 1));
}
