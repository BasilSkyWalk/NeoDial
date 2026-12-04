#include "fosios/window.h"

#include <stddef.h>

#include "fosios/fonts.h"
#include "hal/system.h"

#ifdef FOSIOS_WINDOW_SECTIONS
static const FosiosWindow *current;
#else
extern const FosiosWindow FOSIOS_WINDOW;
static const FosiosWindow *current = &FOSIOS_WINDOW;
#endif
static uint32_t current_wipes;

const FosiosWindow *window_load(void)
{
#ifdef FOSIOS_WINDOW_SECTIONS
    return hal_system_load_faces();
#else
    return &FOSIOS_WINDOW;
#endif
}

void window_follow(const FosiosWindow *window)
{
    current = window;
    current_wipes = hal_system_scene_wipes();
}

bool window_ready(void)
{
    if (current != NULL && hal_system_scene_wipes() != current_wipes) {
        current = NULL;
    }
    return current != NULL;
}

const Font *window_font_medium_15(void)
{
    return window_ready() ? current->medium_15 : &FONT_FOSIOS_REGULAR_12;
}

const Font *window_font_medium_24(void)
{
    return window_ready() ? current->medium_24 : &FONT_FOSIOS_REGULAR_12;
}
