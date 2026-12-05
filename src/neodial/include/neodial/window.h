#pragma once

#include <stdbool.h>

#include "gfx/font.h"

typedef struct NeoDialWindow {
    const Font *medium_15;
    const Font *medium_24;
} NeoDialWindow;

const NeoDialWindow *window_load(void);
void window_follow(const NeoDialWindow *window);
bool window_ready(void);
const Font *window_font_medium_15(void);
const Font *window_font_medium_24(void);

#define FONT_NEODIAL_MEDIUM_15 (*window_font_medium_15())
#define FONT_NEODIAL_MEDIUM_24 (*window_font_medium_24())
