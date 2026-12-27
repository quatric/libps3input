#ifndef INPUT_PS3_H
#define INPUT_PS3_H

/* Controllers, keyboards and mice for PS3 homebrew (PSL1GHT). The PS3 port of libwiiinput and
 * libwiiuinput: the same INPUT_* calls and the same WPAD_BUTTON_* bits. */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef WPAD_BUTTON_A
#define WPAD_BUTTON_LEFT  0x0001u
#define WPAD_BUTTON_RIGHT 0x0002u
#define WPAD_BUTTON_DOWN  0x0004u
#define WPAD_BUTTON_UP    0x0008u
#define WPAD_BUTTON_PLUS  0x0010u /* R1, R2 */
#define WPAD_BUTTON_2     0x0100u /* Triangle */
#define WPAD_BUTTON_1     0x0200u /* Square */
#define WPAD_BUTTON_B     0x0400u /* Circle (Cross on consoles that confirm with Circle) */
#define WPAD_BUTTON_A     0x0800u /* Cross (Circle on consoles that confirm with Circle) */
#define WPAD_BUTTON_MINUS 0x1000u /* L1, L2, SELECT */
#define WPAD_BUTTON_HOME  0x8000u /* START: the PS button belongs to the system */
#endif
#define INPUT_BUTTON_Z      (1u << 28) /* L3 */
#define INPUT_BUTTON_C      (1u << 29) /* R3 */

/* The controller's own buttons (input_device.raw) */
#define PS3_BUTTON_SELECT   0x0001u
#define PS3_BUTTON_L3       0x0002u
#define PS3_BUTTON_R3       0x0004u
#define PS3_BUTTON_START    0x0008u
#define PS3_BUTTON_UP       0x0010u
#define PS3_BUTTON_RIGHT    0x0020u
#define PS3_BUTTON_DOWN     0x0040u
#define PS3_BUTTON_LEFT     0x0080u
#define PS3_BUTTON_L2       0x0100u
#define PS3_BUTTON_R2       0x0200u
#define PS3_BUTTON_L1       0x0400u
#define PS3_BUTTON_R1       0x0800u
#define PS3_BUTTON_TRIANGLE 0x1000u
#define PS3_BUTTON_CIRCLE   0x2000u
#define PS3_BUTTON_CROSS    0x4000u
#define PS3_BUTTON_SQUARE   0x8000u

#define INPUT_MOUSE_LEFT    (1 << 0)
#define INPUT_MOUSE_RIGHT   (1 << 1)
#define INPUT_MOUSE_MIDDLE  (1 << 2)

#define INPUT_STICK_LEFT    0
#define INPUT_STICK_RIGHT   1

typedef enum { INPUT_LED_NUM = 0, INPUT_LED_CAPS, INPUT_LED_SCROLL } input_led;

#define INPUT_INIT_NO_MOUSE    (1u << 1)
#define INPUT_INIT_NO_KEYBOARD (1u << 2)

/* 0, or a negative value when the controllers could not be started. Keyboards and mice are
 * optional: without them the controllers still work. */
int32_t INPUT_Init(void);
int32_t INPUT_InitEx(uint32_t flags);
void INPUT_Shutdown(void);
void INPUT_SetScreenSize(int width, int height); /* 1280 x 720 until set */
void INPUT_Update(void);                         /* once per frame */

uint32_t INPUT_PadsHeld(void); /* controllers only */
uint32_t INPUT_PadsDown(void);
uint32_t INPUT_ButtonsHeld(void); /* controllers + keyboard map */
uint32_t INPUT_ButtonsDown(void);
uint32_t INPUT_ButtonsUp(void);

/* The device used last: "Controller", "BD Remote", "Keyboard", "Mouse", "Virtual" or "" */
const char *INPUT_Source(void);

/* Which button confirms: -1 follows the console's own setting (the default), 0 Circle, 1 Cross. */
void INPUT_SetConfirm(int cross);
bool INPUT_ConfirmIsCross(void);

/* The strongest stick over every controller, -1..1, y up. Returns its magnitude. INPUT_Stick takes
 * out the centre's dead zone, INPUT_StickRaw does not. */
float INPUT_Stick(int which, float *x, float *y, const char **src);
float INPUT_StickRaw(int which, float *x, float *y, const char **src);

/* Buttons pressed by the program itself, as WPAD_BUTTON_* bits: remote control, demos, tests. They
 * stay held until set again. */
void INPUT_VirtualSet(uint32_t held);

/* ---- Pointer and cursor ----
 * The SIXAXIS gives a pointer when INPUT_CURSOR_IR is on: tilting moves it, L3 + R3 centres it. */
bool INPUT_Pointer(float *x, float *y);
float INPUT_Gforce(void);
#define INPUT_CURSOR_IR    (1u << 0) /* SIXAXIS tilt (off by default) */
#define INPUT_CURSOR_MOUSE (1u << 1) /* USB or Bluetooth mouse */
#define INPUT_CURSOR_STICK (1u << 2) /* left analog stick (off by default) */
void INPUT_SetCursorMode(uint32_t modes);
uint32_t INPUT_GetCursorMode(void);
bool INPUT_CursorActive(void);
void INPUT_CursorPosition(int *x, int *y);
bool INPUT_CursorMoved(void);

/* ---- One by one ---- */
typedef enum { INPUT_DEV_PAD = 0, INPUT_DEV_BDREMOTE } input_device_kind;

typedef struct {
    input_device_kind kind;
    int port; /* 0..6 */
    const char *name;
    uint32_t held; /* WPAD_BUTTON_* | INPUT_BUTTON_* */
    uint32_t down;
    uint32_t raw;         /* PS3_BUTTON_* */
    float lx, ly, rx, ry; /* -1..1, y up */
    float lt, rt;         /* L2 / R2, 0..1 */
    int battery;          /* always -1: the system does not tell programs */
    uint16_t vid, pid;
    uint8_t pressure[12]; /* right, left, up, down, triangle, circle, cross, square, L1, R1, L2, R2 */
    bool has_pressure, has_sensors, has_rumble;
    float ax, ay, az, gyro; /* SIXAXIS: g along each axis, and the turn rate, centred on 0 */
    uint8_t bd_code;        /* the BD remote's key, 0xFF when none */
} input_device;

int INPUT_DeviceCount(void);
bool INPUT_DeviceGet(int index, input_device *out);
void INPUT_DeviceRumble(int index, bool on);
void INPUT_DeviceRumbleEx(int index, bool small, uint8_t large); /* large: 0..255 */

/* ---- Keyboard (USB HID usage codes, e.g. 0x28 = Enter) ---- */
bool INPUT_KeyboardConnected(void);
bool INPUT_KeyHeld(uint8_t keycode);
bool INPUT_KeyPressed(uint8_t keycode); /* since the last INPUT_Update() */
bool INPUT_KeyReleased(uint8_t keycode);
int32_t INPUT_KeyboardSetLed(input_led led, bool on);

#define INPUT_MOD_SHIFT (1 << 0)
#define INPUT_MOD_CTRL  (1 << 1)
#define INPUT_MOD_ALT   (1 << 2)
#define INPUT_MOD_GUI   (1 << 3)
uint8_t INPUT_KeyModifiers(void);

typedef struct {
    uint8_t code; /* USB HID usage code */
    char ch;      /* printable ASCII (US layout), else 0 */
    uint8_t mods; /* INPUT_MOD_* */
} input_key_event;

bool INPUT_KeyPop(input_key_event *ev);

/* The default: arrows = D-pad, Enter = A, Backspace = B, X = 1, Y = 2, Delete = -, Insert = +,
 * Esc / Home = HOME. */
void INPUT_KeyboardMapClear(void);
void INPUT_KeyboardMapSet(uint8_t keycode, uint32_t button);
uint32_t INPUT_KeyboardPadHeld(void);
uint32_t INPUT_KeyboardPadDown(void);

/* ---- Mouse ---- */
bool INPUT_MouseConnected(void);
void INPUT_MousePosition(int *x, int *y);
void INPUT_MouseSetPosition(int x, int y);
void INPUT_MouseSetSpeed(int multiplier);
void INPUT_MouseDelta(int *dx, int *dy, int *wheel);
uint8_t INPUT_MouseButtonsHeld(void);
uint8_t INPUT_MouseButtonsPressed(void);
uint8_t INPUT_MouseButtonsReleased(void);

#ifdef __cplusplus
}
#endif

#endif
