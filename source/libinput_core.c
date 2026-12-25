#include "libinput_internal.h"

int inpw_screen_w = 1280, inpw_screen_h = 720;

static bool initialized;
static const char *source_name = "";

void inpw_set_source(const char *name)
{
    source_name = name;
}
const char *INPUT_Source(void)
{
    return source_name;
}

int32_t INPUT_Init(void)
{
    return INPUT_InitEx(0);
}

int32_t INPUT_InitEx(uint32_t flags)
{
    if (initialized) return 0;
    int r = inpw_pads_init();
    if (r != 0) return r;
    inpw_keyboard_reset();
    if (!(flags & INPUT_INIT_NO_KEYBOARD)) inpw_keyboard_init();
    if (!(flags & INPUT_INIT_NO_MOUSE)) inpw_mouse_init();
    initialized = true;
    return 0;
}

void INPUT_Shutdown(void)
{
    if (!initialized) return;
    inpw_mouse_shutdown();
    inpw_keyboard_shutdown();
    inpw_pads_shutdown();
    initialized = false;
}

void INPUT_SetScreenSize(int width, int height)
{
    if (width < 1 || height < 1) return;
    inpw_screen_w = width;
    inpw_screen_h = height;
    inpw_mouse_set_bounds(width, height);
}

void INPUT_Update(void)
{
    if (!initialized) return;
    /* Keyboard and mouse first so their maps are current for the pads. */
    inpw_keyboard_update();
    inpw_mouse_update();
    inpw_pads_update();
    inpw_cursor_update();
}
