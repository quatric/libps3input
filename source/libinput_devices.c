/* The system's controller, keyboard and mouse drivers (sys_io). */
#include <string.h>
#include <io/kb.h>
#include <io/mouse.h>
#include <io/pad.h>
#include <sysutil/sysutil.h>
#include "libinput_internal.h"

#define PADS       7
#define KEYBOARDS  2
#define MICE       2
#define TYPE_BD    4 /* ioPadGetDataExtra: a BD remote */

static bool pads_on, kb_on, mouse_on;
static struct {
    bool on, ready;
    input_device dev;
    uint32_t prev;
    padActParam motor;
} pads[PADS];
static uint32_t held_now, held_before, pads_now, pads_before, virtual_held;
static int confirm = -1;
static bool confirm_system = true;
static float tilt_x, tilt_y;
static bool tilt_on;

/* ---------------------------------------------------------------- controllers */

int inpw_pads_init(void)
{
    s32 r = ioPadInit(PADS);
    /* already started by the program: fine */
    if (r != 0 && (u32)r != 0x80121102) return r;
    pads_on = r == 0;
    memset(pads, 0, sizeof(pads));
    held_now = held_before = pads_now = pads_before = 0;
    s32 v = 1;
    if (sysUtilGetSystemParamInt(SYSUTIL_SYSTEMPARAM_ID_ENTER_BUTTON_ASSIGN, &v) == 0) confirm_system = v != 0;
    tilt_x = inpw_screen_w / 2.0f;
    tilt_y = inpw_screen_h / 2.0f;
    return 0;
}

void inpw_pads_shutdown(void)
{
    for (int i = 0; i < PADS; i++)
        if (pads[i].on && (pads[i].motor.small_motor || pads[i].motor.large_motor)) {
            memset(&pads[i].motor, 0, sizeof(pads[i].motor));
            ioPadSetActDirect(i, &pads[i].motor);
        }
    if (pads_on) ioPadEnd();
    pads_on = false;
}

static void attach(int port, const padInfo *info)
{
    padCapabilityInfo cap;
    input_device *d = &pads[port].dev;

    memset(&pads[port], 0, sizeof(pads[port]));
    pads[port].on = true;
    d->port = port;
    d->battery = -1;
    d->bd_code = 0xFF;
    d->name = "Controller";
    d->vid = info->vendor_id[port];
    d->pid = info->product_id[port];
    memset(&cap, 0, sizeof(cap));
    if (ioPadGetCapabilityInfo(port, &cap) == 0) {
        d->has_pressure = cap.has_pressure;
        d->has_sensors = cap.has_sensors;
        d->has_rumble = cap.has_vibrate;
    }
    if (d->has_pressure) ioPadSetPressMode(port, 1);
    if (d->has_sensors) ioPadSetSensorMode(port, 1);
}

static void tilt(const input_device *d)
{
    if (!(INPUT_GetCursorMode() & INPUT_CURSOR_IR) || !d->has_sensors) return;
    if ((d->raw & (PS3_BUTTON_L3 | PS3_BUTTON_R3)) == (PS3_BUTTON_L3 | PS3_BUTTON_R3)) {
        tilt_x = inpw_screen_w / 2.0f;
        tilt_y = inpw_screen_h / 2.0f;
    }
    float x = -d->ax, y = d->az; /* rolled right moves right, nose up moves up */
    if (inpw_deadzone(&x, &y) > 0.0f) {
        tilt_x += x * inpw_screen_w / 60.0f;
        tilt_y -= y * inpw_screen_w / 60.0f;
    }
    if (tilt_x < 0) tilt_x = 0;
    if (tilt_y < 0) tilt_y = 0;
    if (tilt_x > inpw_screen_w - 1) tilt_x = inpw_screen_w - 1;
    if (tilt_y > inpw_screen_h - 1) tilt_y = inpw_screen_h - 1;
    tilt_on = true;
}

void inpw_pads_update(void)
{
    padInfo info;
    padData data;
    bool cross = INPUT_ConfirmIsCross();

    held_before = held_now;
    pads_before = pads_now;
    pads_now = virtual_held;
    tilt_on = false;
    if (virtual_held & ~pads_before) inpw_set_source("Virtual");

    memset(&info, 0, sizeof(info));
    if (ioPadGetInfo(&info) != 0) info.connected = 0;
    for (int i = 0; i < PADS; i++) {
        input_device *d = &pads[i].dev;
        if (!info.connected || !(info.status[i] & 1)) {
            pads[i].on = false;
            continue;
        }
        if (!pads[i].on) attach(i, &info);

        u32 type = 0;
        memset(&data, 0, sizeof(data));
        /* no length: nothing changed since the last frame */
        if (ioPadGetDataExtra(i, &type, &data) == 0 && data.len > 0) {
            if (type == TYPE_BD) {
                d->kind = INPUT_DEV_BDREMOTE;
                d->name = "BD Remote";
                d->bd_code = (uint8_t)data.button[25];
                d->raw = inpw_bd_raw(d->bd_code);
            } else {
                inpw_decode_pad(data.button, data.len, d->has_pressure, d->has_sensors, d);
            }
        }
        /* While the system's own menu has the controller (bit 0 of info), nothing is pressed here. */
        d->held = (info.info & 1) ? 0 : inpw_fold(d->raw, cross);
        /* What was held when it was plugged in, or when the program started, is not a new press. */
        if (!pads[i].ready) {
            pads[i].ready = true;
            pads[i].prev = d->held;
            held_before |= d->held;
            pads_before |= d->held;
        }
        d->down = d->held & ~pads[i].prev;
        pads[i].prev = d->held;
        pads_now |= d->held;
        if (d->down) inpw_set_source(d->name);
        tilt(d);
    }
    held_now = pads_now | INPUT_KeyboardPadHeld();
}

void INPUT_SetConfirm(int cross)
{
    confirm = cross;
}
bool INPUT_ConfirmIsCross(void)
{
    return confirm < 0 ? confirm_system : confirm != 0;
}
void INPUT_VirtualSet(uint32_t held)
{
    virtual_held = held;
}

uint32_t INPUT_PadsHeld(void)
{
    return pads_now;
}
uint32_t INPUT_PadsDown(void)
{
    return pads_now & ~pads_before;
}
uint32_t INPUT_ButtonsHeld(void)
{
    return held_now;
}
uint32_t INPUT_ButtonsDown(void)
{
    /* a key tapped within one frame is down without being held */
    return (held_now & ~held_before) | (INPUT_KeyboardPadDown() & ~held_before);
}
uint32_t INPUT_ButtonsUp(void)
{
    return held_before & ~held_now;
}

static float stick(int which, float *x, float *y, const char **src, bool raw)
{
    float best = 0.0f, bx = 0.0f, by = 0.0f;
    const char *name = "";
    for (int i = 0; i < PADS; i++) {
        if (!pads[i].on) continue;
        const input_device *d = &pads[i].dev;
        float sx = which == INPUT_STICK_RIGHT ? d->rx : d->lx, sy = which == INPUT_STICK_RIGHT ? d->ry : d->ly;
        float ux = sx, uy = sy, mag = inpw_deadzone(&ux, &uy);
        if (raw) {
            mag = __builtin_sqrtf(sx * sx + sy * sy);
            ux = sx;
            uy = sy;
        }
        if (mag > best) {
            best = mag;
            bx = ux;
            by = uy;
            name = d->name;
        }
    }
    if (x) *x = bx;
    if (y) *y = by;
    if (src) *src = name;
    return best;
}
float INPUT_Stick(int which, float *x, float *y, const char **src)
{
    return stick(which, x, y, src, false);
}
float INPUT_StickRaw(int which, float *x, float *y, const char **src)
{
    return stick(which, x, y, src, true);
}

bool INPUT_Pointer(float *x, float *y)
{
    if (x) *x = tilt_x;
    if (y) *y = tilt_y;
    return tilt_on;
}

float INPUT_Gforce(void)
{
    float best = 0.0f;
    for (int i = 0; i < PADS; i++) {
        const input_device *d = &pads[i].dev;
        if (!pads[i].on || !d->has_sensors) continue;
        float g = __builtin_sqrtf(d->ax * d->ax + d->ay * d->ay + d->az * d->az);
        if (g > best) best = g;
    }
    return best;
}

static int port_at(int index)
{
    for (int i = 0; i < PADS; i++)
        if (pads[i].on && index-- == 0) return i;
    return -1;
}
int INPUT_DeviceCount(void)
{
    int n = 0;
    for (int i = 0; i < PADS; i++)
        n += pads[i].on;
    return n;
}
bool INPUT_DeviceGet(int index, input_device *out)
{
    int p = index < 0 ? -1 : port_at(index);
    if (p < 0) return false;
    if (out) *out = pads[p].dev;
    return true;
}
void INPUT_DeviceRumbleEx(int index, bool small, uint8_t large)
{
    int p = index < 0 ? -1 : port_at(index);
    if (p < 0 || !pads[p].dev.has_rumble) return;
    memset(&pads[p].motor, 0, sizeof(pads[p].motor));
    pads[p].motor.small_motor = small;
    pads[p].motor.large_motor = large;
    ioPadSetActDirect(p, &pads[p].motor);
}
void INPUT_DeviceRumble(int index, bool on)
{
    INPUT_DeviceRumbleEx(index, on, on ? 200 : 0);
}

/* ---------------------------------------------------------------- keyboard */

static bool kb_there[KEYBOARDS];
static KbLed leds;

void inpw_keyboard_init(void)
{
    inpw_keyboard_reset();
    memset(kb_there, 0, sizeof(kb_there));
    memset(&leds, 0, sizeof(leds));
    kb_on = ioKbInit(KEYBOARDS) == 0;
}

void inpw_keyboard_shutdown(void)
{
    if (kb_on) ioKbEnd();
    kb_on = false;
    memset(kb_there, 0, sizeof(kb_there));
}

void inpw_keyboard_update(void)
{
    static KbData data;
    KbInfo info;

    inpw_keyboard_begin();
    if (!kb_on) return;
    memset(&info, 0, sizeof(info));
    if (ioKbGetInfo(&info) != 0) return;
    for (int i = 0; i < KEYBOARDS; i++) {
        if (!(info.status[i] & 1)) {
            if (kb_there[i]) inpw_keyboard_release_all();
            kb_there[i] = false;
            continue;
        }
        if (!kb_there[i]) {
            /* every key held, as HID usage codes, instead of the system's typed characters */
            kb_there[i] = true;
            ioKbSetReadMode(i, KB_RMODE_PACKET);
            ioKbSetCodeType(i, KB_CODETYPE_RAW);
            ioKbClearBuf(i);
        }
        /* several packets can be waiting; a tap shorter than a frame is in the ones between */
        for (int n = 0; n < 8; n++) {
            data.nb_keycode = 0;
            if (ioKbRead(i, &data) != 0 || data.nb_keycode <= 0) break;
            int count = data.nb_keycode > MAX_KEYCODES ? MAX_KEYCODES : data.nb_keycode;
            inpw_keyboard_packet(data.keycode, count, (uint8_t)data.mkey._KbMkeyU.mkeys);
        }
    }
}

bool INPUT_KeyboardConnected(void)
{
    for (int i = 0; i < KEYBOARDS; i++)
        if (kb_there[i]) return true;
    return false;
}

int32_t INPUT_KeyboardSetLed(input_led led, bool on)
{
    int32_t r = -1;
    uint32_t bit = 1u << (int)led; /* num, caps, scroll: bits 0, 1, 2 */
    leds._KbLedU.leds = on ? leds._KbLedU.leds | bit : leds._KbLedU.leds & ~bit;
    for (int i = 0; i < KEYBOARDS; i++)
        if (kb_there[i]) r = ioKbSetLEDStatus(i, leds);
    return r;
}

/* ---------------------------------------------------------------- mouse */

static uint8_t mouse_held[MICE];

void inpw_mouse_init(void)
{
    memset(mouse_held, 0, sizeof(mouse_held));
    mouse_on = ioMouseInit(MICE) == 0;
}

void inpw_mouse_shutdown(void)
{
    if (mouse_on) ioMouseEnd();
    mouse_on = false;
}

void inpw_mouse_take(int *dx, int *dy, int *wheel, uint8_t *held, uint8_t *pressed, bool *connected)
{
    static mouseInfo info;
    mouseDataList list;

    *dx = *dy = *wheel = 0;
    *held = *pressed = 0;
    *connected = false;
    if (!mouse_on || ioMouseGetInfo(&info) != 0) return;
    for (int i = 0; i < MICE; i++) {
        if (!(info.status[i] & 1)) {
            mouse_held[i] = 0;
            continue;
        }
        *connected = true;
        memset(&list, 0, sizeof(list));
        if (ioMouseGetDataList(i, &list) == 0) {
            for (u32 n = 0; n < list.count && n < MOUSE_MAX_DATA_LIST; n++) {
                const mouseData *m = &list.list[n];
                if (!m->update) continue;
                *dx += m->x_axis;
                *dy += m->y_axis;
                *wheel += m->wheel;
                *pressed |= m->buttons & ~mouse_held[i];
                mouse_held[i] = m->buttons;
            }
        }
        *held |= mouse_held[i];
    }
}
