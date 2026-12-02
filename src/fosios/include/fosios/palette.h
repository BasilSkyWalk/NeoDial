#pragma once

#include "gfx/color.h"

typedef enum PaletteKind {
    PALETTE_PAPER,
    PALETTE_INK,
    PALETTE_COUNT
} PaletteKind;

typedef struct Palette {
    Color bg;
    Color ink;
    Color mute;
    Color faint;
    Color acc;
    Color sel_bg;
    Color sel_ink;
    Color sel_mute;
} Palette;

const Palette *palette_of(PaletteKind kind);
