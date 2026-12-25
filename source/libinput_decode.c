/* Turning the system's reports into buttons, sticks and characters. Nothing here calls the PS3. */
#include <math.h>
#include <string.h>
#include "libinput_internal.h"

#define DEADZONE 0.18f

static float axis(uint16_t v)
{
    float f = ((int)(v & 0xFF) - 128) / 127.0f;
    return f < -1.0f ? -1.0f : f;
}

void inpw_decode_pad(const uint16_t *c, int len, bool pressure, bool sensors, input_device *d)
{
    if (len < 8) return;
    d->raw = (c[2] & 0xFF) | (uint32_t)(c[3] & 0xFF) << 8;
    d->rx = axis(c[4]);
    d->ry = -axis(c[5]);
    d->lx = axis(c[6]);
    d->ly = -axis(c[7]);
    d->lt = (d->raw & PS3_BUTTON_L2) ? 1.0f : 0.0f;
    d->rt = (d->raw & PS3_BUTTON_R2) ? 1.0f : 0.0f;
    if (pressure && len >= 20) {
        for (int i = 0; i < 12; i++)
            d->pressure[i] = (uint8_t)c[8 + i];
        d->lt = d->pressure[10] / 255.0f;
        d->rt = d->pressure[11] / 255.0f;
    }
    if (sensors && len >= 24) {
        /* 10 bits each: 512 at rest, 113 to 1 g */
        d->ax = ((int)(c[20] & 0x3FF) - 512) / 113.0f;
        d->ay = ((int)(c[21] & 0x3FF) - 512) / 113.0f;
        d->az = ((int)(c[22] & 0x3FF) - 512) / 113.0f;
        d->gyro = ((int)(c[23] & 0x3FF) - 512) / 123.0f;
    }
}

uint32_t inpw_fold(uint32_t raw, bool confirm_cross)
{
    static const struct {
        uint32_t from, to;
    } map[] = {
        {PS3_BUTTON_UP, WPAD_BUTTON_UP},
        {PS3_BUTTON_DOWN, WPAD_BUTTON_DOWN},
        {PS3_BUTTON_LEFT, WPAD_BUTTON_LEFT},
        {PS3_BUTTON_RIGHT, WPAD_BUTTON_RIGHT},
        {PS3_BUTTON_TRIANGLE, WPAD_BUTTON_2},
        {PS3_BUTTON_SQUARE, WPAD_BUTTON_1},
        {PS3_BUTTON_R1 | PS3_BUTTON_R2, WPAD_BUTTON_PLUS},
        {PS3_BUTTON_L1 | PS3_BUTTON_L2 | PS3_BUTTON_SELECT, WPAD_BUTTON_MINUS},
        {PS3_BUTTON_START, WPAD_BUTTON_HOME},
        {PS3_BUTTON_L3, INPUT_BUTTON_Z},
        {PS3_BUTTON_R3, INPUT_BUTTON_C},
    };
    uint32_t out = 0;
    for (unsigned i = 0; i < sizeof(map) / sizeof(map[0]); i++)
        if (raw & map[i].from) out |= map[i].to;
    if (raw & PS3_BUTTON_CROSS) out |= confirm_cross ? WPAD_BUTTON_A : WPAD_BUTTON_B;
    if (raw & PS3_BUTTON_CIRCLE) out |= confirm_cross ? WPAD_BUTTON_B : WPAD_BUTTON_A;
    return out;
}

uint32_t inpw_bd_raw(uint8_t code)
{
    /* 0x50-0x5F are the controller's buttons in the order of its report */
    static const uint32_t pad[16] = {PS3_BUTTON_SELECT,   PS3_BUTTON_L3,     PS3_BUTTON_R3,    PS3_BUTTON_START,
                                     PS3_BUTTON_UP,       PS3_BUTTON_RIGHT,  PS3_BUTTON_DOWN,  PS3_BUTTON_LEFT,
                                     PS3_BUTTON_L2,       PS3_BUTTON_R2,     PS3_BUTTON_L1,    PS3_BUTTON_R1,
                                     PS3_BUTTON_TRIANGLE, PS3_BUTTON_CIRCLE, PS3_BUTTON_CROSS, PS3_BUTTON_SQUARE};
    if (code >= 0x50 && code <= 0x5F) return pad[code - 0x50];
    switch (code) {
    case 0x0B: /* ENTER */
        return PS3_BUTTON_CROSS;
    case 0x0E: /* RETURN */
        return PS3_BUTTON_CIRCLE;
    case 0x1A: /* TOP MENU */
        return PS3_BUTTON_START;
    case 0x40: /* POP UP / MENU */
        return PS3_BUTTON_TRIANGLE;
    case 0x30: /* PREV */
        return PS3_BUTTON_L1;
    case 0x31: /* NEXT */
        return PS3_BUTTON_R1;
    }
    return 0;
}

float inpw_deadzone(float *x, float *y)
{
    float mag = sqrtf(*x * *x + *y * *y);
    if (mag <= DEADZONE) {
        *x = *y = 0.0f;
        return 0.0f;
    }
    float to = (mag > 1.0f ? 1.0f : mag) - DEADZONE;
    to /= 1.0f - DEADZONE;
    *x *= to / mag;
    *y *= to / mag;
    return to;
}

/* ---- keyboard ---- */

#define KEY_BYTES     (256 / 8)
#define QUEUE_LEN     64
#define BIT_GET(a, k) ((a)[(k) >> 3] & (1 << ((k) & 7)))
#define BIT_SET(a, k) ((a)[(k) >> 3] |= (1 << ((k) & 7)))

static uint8_t held[KEY_BYTES], pressed[KEY_BYTES], released[KEY_BYTES];
static input_key_event queue[QUEUE_LEN];
static int q_head, q_tail;
static bool caps;
static uint32_t key_map[256];

char inpw_key_char(uint8_t code, bool shift, bool caps_on)
{
    static const char plain[] = "abcdefghijklmnopqrstuvwxyz1234567890\n\x1b\b\t -=[]\\#;'`,./";
    static const char shifted[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\n\x1b\b\t _+{}|~:\"~<>?";
    static const char keypad[] = "/*-+\n1234567890."; /* 0x54.. */
    char c = 0;

    if (code >= 0x04 && code <= 0x38) {
        c = (shift ? shifted : plain)[code - 0x04];
        if (code <= 0x1D && caps_on) c ^= 0x20;
    } else if (code >= 0x54 && code <= 0x63) {
        c = keypad[code - 0x54];
    }
    return (c >= 0x20 && c < 0x7F) ? c : 0;
}

static uint8_t mods_of(const uint8_t *keys)
{
    uint8_t hid = keys[0xE0 >> 3], m = 0;
    if (hid & 0x22) m |= INPUT_MOD_SHIFT;
    if (hid & 0x11) m |= INPUT_MOD_CTRL;
    if (hid & 0x44) m |= INPUT_MOD_ALT;
    if (hid & 0x88) m |= INPUT_MOD_GUI;
    return m;
}

void inpw_keyboard_packet(const uint16_t *codes, int count, uint8_t mods)
{
    uint8_t now[KEY_BYTES] = {0};
    bool typed = false;

    for (int i = 0; i < count; i++) {
        uint8_t k = codes[i] & 0xFF;
        if (k >= 0x04) BIT_SET(now, k); /* 1-3 are the keyboard's error codes */
    }
    now[0xE0 >> 3] = mods;

    for (int k = 0; k < 256; k++) {
        bool is = BIT_GET(now, k) != 0, was = BIT_GET(held, k) != 0;
        if (is == was) continue;
        if (!is) {
            BIT_SET(released, k);
            continue;
        }
        BIT_SET(pressed, k);
        typed = true;
        if (k == 0x39) {
            caps = !caps;
        } else if (k < 0xE0 || k > 0xE7) {
            int next = (q_head + 1) % QUEUE_LEN;
            if (next != q_tail) {
                uint8_t m = mods_of(now);
                queue[q_head] =
                    (input_key_event){(uint8_t)k, inpw_key_char((uint8_t)k, m & INPUT_MOD_SHIFT, caps), m};
                q_head = next;
            }
        }
    }
    memcpy(held, now, sizeof(held));
    if (typed) inpw_set_source("Keyboard");
}

void inpw_keyboard_begin(void)
{
    memset(pressed, 0, sizeof(pressed));
    memset(released, 0, sizeof(released));
}

void inpw_keyboard_release_all(void)
{
    inpw_keyboard_packet(NULL, 0, 0);
}

void inpw_keyboard_reset(void)
{
    memset(held, 0, sizeof(held));
    inpw_keyboard_begin();
    q_head = q_tail = 0;
    caps = false;

    INPUT_KeyboardMapClear();
    INPUT_KeyboardMapSet(0x52, WPAD_BUTTON_UP);
    INPUT_KeyboardMapSet(0x51, WPAD_BUTTON_DOWN);
    INPUT_KeyboardMapSet(0x50, WPAD_BUTTON_LEFT);
    INPUT_KeyboardMapSet(0x4F, WPAD_BUTTON_RIGHT);
    INPUT_KeyboardMapSet(0x28, WPAD_BUTTON_A);     /* Enter */
    INPUT_KeyboardMapSet(0x58, WPAD_BUTTON_A);     /* Enter (numpad) */
    INPUT_KeyboardMapSet(0x2A, WPAD_BUTTON_B);     /* Backspace */
    INPUT_KeyboardMapSet(0x1B, WPAD_BUTTON_1);     /* X */
    INPUT_KeyboardMapSet(0x1C, WPAD_BUTTON_2);     /* Y */
    INPUT_KeyboardMapSet(0x4C, WPAD_BUTTON_MINUS); /* Delete */
    INPUT_KeyboardMapSet(0x49, WPAD_BUTTON_PLUS);  /* Insert */
    INPUT_KeyboardMapSet(0x29, WPAD_BUTTON_HOME);  /* Esc */
    INPUT_KeyboardMapSet(0x4A, WPAD_BUTTON_HOME);  /* Home */
}

bool INPUT_KeyHeld(uint8_t k)
{
    return BIT_GET(held, k) != 0;
}
bool INPUT_KeyPressed(uint8_t k)
{
    return BIT_GET(pressed, k) != 0;
}
bool INPUT_KeyReleased(uint8_t k)
{
    return BIT_GET(released, k) != 0;
}
uint8_t INPUT_KeyModifiers(void)
{
    return mods_of(held);
}

bool INPUT_KeyPop(input_key_event *ev)
{
    if (q_tail == q_head) return false;
    if (ev) *ev = queue[q_tail];
    q_tail = (q_tail + 1) % QUEUE_LEN;
    return true;
}

void INPUT_KeyboardMapClear(void)
{
    memset(key_map, 0, sizeof(key_map));
}
void INPUT_KeyboardMapSet(uint8_t keycode, uint32_t button)
{
    key_map[keycode] = button;
}

static uint32_t pad_map(const uint8_t *keys)
{
    uint32_t out = 0;
    for (int i = 0; i < 256; i++)
        if (key_map[i] && BIT_GET(keys, i)) out |= key_map[i];
    return out;
}
uint32_t INPUT_KeyboardPadHeld(void)
{
    return pad_map(held);
}
uint32_t INPUT_KeyboardPadDown(void)
{
    return pad_map(pressed);
}
