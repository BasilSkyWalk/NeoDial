#pragma once

#include <stdbool.h>

#include "gfx/font.h"

typedef struct FosiosWindow {
    const Font *medium_15;
    const Font *medium_24;
} FosiosWindow;

const FosiosWindow *window_load(void);
void window_follow(const FosiosWindow *window);
bool window_ready(void);
const Font *window_font_medium_15(void);
const Font *window_font_medium_24(void);

#define FONT_FOSIOS_MEDIUM_15 (*window_font_medium_15())
#define FONT_FOSIOS_MEDIUM_24 (*window_font_medium_24())
