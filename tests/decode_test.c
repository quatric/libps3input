/* Host test of the decoding: make test */
#include <stdio.h>
#include <string.h>
#include "../source/libinput_internal.h"

static int bad;
#define CHECK(x) ((x) ? (void)0 : (void)(bad++, printf("line %d: %s\n", __LINE__, #x)))

void inpw_set_source(const char *n)
{
    (void)n;
}

int main(void)
{
    uint16_t c[24] = {0};
    input_device d;
    memset(&d, 0, sizeof(d));

    c[2] = 0x18;                        /* START, UP */
    c[3] = 0x41;                        /* CROSS, L2 */
    c[4] = 255, c[5] = 0;               /* right stick: right, up */
    c[6] = 128, c[7] = 128;             /* left: centred */
    c[18] = 51;                         /* L2's pressure */
    c[20] = 512, c[21] = 512 - 113, c[22] = 512, c[23] = 512;
    inpw_decode_pad(c, 24, true, true, &d);
    CHECK(d.raw == (PS3_BUTTON_START | PS3_BUTTON_UP | PS3_BUTTON_CROSS | PS3_BUTTON_L2));
    CHECK(d.rx > 0.99f && d.ry > 0.99f && d.lx == 0.0f && d.ly == 0.0f);
    CHECK(d.lt > 0.19f && d.lt < 0.21f && d.rt == 0.0f);
    CHECK(d.ax == 0.0f && d.ay == -1.0f && d.gyro == 0.0f);
    input_device same = d;
    inpw_decode_pad(c, 0, true, true, &d); /* no new report: nothing changes */
    CHECK(memcmp(&same, &d, sizeof(d)) == 0);

    CHECK(inpw_fold(PS3_BUTTON_CROSS, true) == WPAD_BUTTON_A && inpw_fold(PS3_BUTTON_CROSS, false) == WPAD_BUTTON_B);
    CHECK(inpw_fold(PS3_BUTTON_CIRCLE, true) == WPAD_BUTTON_B && inpw_fold(PS3_BUTTON_CIRCLE, false) == WPAD_BUTTON_A);
    CHECK(inpw_fold(PS3_BUTTON_R2 | PS3_BUTTON_SELECT, true) == (WPAD_BUTTON_PLUS | WPAD_BUTTON_MINUS));
    CHECK(inpw_bd_raw(0x54) == PS3_BUTTON_UP && inpw_bd_raw(0x5E) == PS3_BUTTON_CROSS);
    CHECK(inpw_bd_raw(0x0B) == PS3_BUTTON_CROSS && inpw_bd_raw(0xFF) == 0);

    float x = 0.1f, y = 0.1f;
    CHECK(inpw_deadzone(&x, &y) == 0.0f && x == 0.0f);
    x = 1.0f, y = 0.0f;
    CHECK(inpw_deadzone(&x, &y) > 0.999f && x > 0.999f);

    input_key_event ev;
    uint16_t keys[2] = {0x8004, 0x28};
    inpw_keyboard_reset();
    inpw_keyboard_packet(keys, 2, 0x02); /* left Shift + A, Enter */
    CHECK(INPUT_KeyHeld(0x04) && INPUT_KeyPressed(0x28) && INPUT_KeyModifiers() == INPUT_MOD_SHIFT);
    CHECK(INPUT_KeyPop(&ev) && ev.code == 0x04 && ev.ch == 'A' && ev.mods == INPUT_MOD_SHIFT);
    CHECK(INPUT_KeyPop(&ev) && ev.code == 0x28 && ev.ch == 0 && !INPUT_KeyPop(&ev));
    CHECK(INPUT_KeyboardPadDown() == WPAD_BUTTON_A);
    inpw_keyboard_begin();
    CHECK(!INPUT_KeyPressed(0x04) && INPUT_KeyHeld(0x04));
    inpw_keyboard_release_all();
    CHECK(INPUT_KeyReleased(0x04) && !INPUT_KeyHeld(0x04) && !INPUT_KeyModifiers());
    uint16_t caps = 0x39, a = 0x04;
    inpw_keyboard_packet(&caps, 1, 0);
    inpw_keyboard_packet(&a, 1, 0);
    CHECK(INPUT_KeyPop(&ev) && ev.ch == 'A');
    CHECK(inpw_key_char(0x59, false, false) == '1' && inpw_key_char(0x62, false, false) == '0');
    CHECK(inpw_key_char(0x54, false, false) == '/' && inpw_key_char(0x63, false, false) == '.');
    CHECK(inpw_key_char(0x38, true, false) == '?' && inpw_key_char(0x65, false, false) == 0);

    printf(bad ? "%d failed\n" : "decode_test: all passed\n", bad);
    return bad != 0;
}
