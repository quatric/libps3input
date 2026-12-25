#ifndef LIBINPUT_INTERNAL_H
#define LIBINPUT_INTERNAL_H

#include "input_ps3.h"

extern int inpw_screen_w, inpw_screen_h;
void inpw_set_source(const char *name);

/* ---- decoding, without the system (libinput_decode.c): tested on the host ---- */

/* The system's report for one controller: `code` is padData's button array. */
void inpw_decode_pad(const uint16_t *code, int len, bool pressure, bool sensors, input_device *d);
uint32_t inpw_fold(uint32_t raw, bool confirm_cross);
/* The BD remote's keys that have a controller button, as PS3_BUTTON_* bits. */
uint32_t inpw_bd_raw(uint8_t code);
float inpw_deadzone(float *x, float *y);
char inpw_key_char(uint8_t code, bool shift, bool caps);

/* A keyboard packet: every key held now. `mods` is laid out like HID's modifier byte. */
void inpw_keyboard_packet(const uint16_t *codes, int count, uint8_t mods);
void inpw_keyboard_begin(void); /* a new frame: forget its edges */
void inpw_keyboard_release_all(void);
void inpw_keyboard_reset(void);

/* ---- the system's drivers (libinput_devices.c) ---- */
int inpw_pads_init(void);
void inpw_pads_shutdown(void);
void inpw_pads_update(void);
void inpw_keyboard_init(void);
void inpw_keyboard_shutdown(void);
void inpw_keyboard_update(void);
void inpw_mouse_init(void);
void inpw_mouse_shutdown(void);
void inpw_mouse_take(int *dx, int *dy, int *wheel, uint8_t *held, uint8_t *pressed, bool *connected);

void inpw_mouse_update(void);
void inpw_mouse_set_bounds(int w, int h);
void inpw_cursor_update(void);

#endif
