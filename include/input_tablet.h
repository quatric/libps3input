#ifndef INPUT_TABLET_H
#define INPUT_TABLET_H

/* Pen tablets on the PS3's USB ports, with the calls of libwiiinput's input_tablet.h: USB HID pen tablets (Wacom, Huion,
 * XP-Pen, Gaomon and others that describe their pen) and the THQ uDraw GameTablet for the PS3. Link with -lusb too.
 * The USB driver only runs between TB_Init() and TB_Shutdown(). */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TB_BUTTON_TIP     (1 << 0) /* the pen is pressed on the tablet */
#define TB_BUTTON_BARREL  (1 << 1)
#define TB_BUTTON_BARREL2 (1 << 2)

typedef struct {
    uint16_t vid, pid;
    int32_t max_x, max_y; /* coordinate range, from 0 */
    uint32_t max_pressure;
    bool has_eraser;
    bool udraw;
} tb_info;

typedef struct {
    int32_t x, y;   /* tablet units, 0..max_x / 0..max_y */
    float nx, ny;   /* the same as 0..1 */
    float pressure; /* 0..1; a finger on a uDraw gives 0.5 */
    uint32_t raw_pressure;
    uint8_t buttons; /* TB_BUTTON_* */
    bool in_range;   /* the pen is near enough to be tracked */
    bool eraser;     /* the pen is upside down */
    bool finger;     /* a finger rather than the pen */
    uint16_t pad;    /* the tablet's own buttons, bit n = button n */
} tb_sample;

int32_t TB_Init(void); /* 0, or the system's error */
void TB_Shutdown(void);
bool TB_Connected(void);
bool TB_GetInfo(tb_info *info);
void TB_GetState(tb_sample *out); /* the latest */
bool TB_Pop(tb_sample *out);      /* every report since the last call, oldest first; false: no more */
/* The tablet's area fitted into w x h with its shape kept, so circles stay round. */
void TB_ToScreen(const tb_sample *s, int w, int h, int *x, int *y);

#ifdef __cplusplus
}
#endif
#endif
