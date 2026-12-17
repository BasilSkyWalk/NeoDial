#pragma once

#include "gfx/color.h"

typedef enum PaletteKind {
    PALETTE_PAPER,
    PALETTE_INK,
    PALETTE_AUTO,
    PALETTE_COUNT
} PaletteKind;

enum {
    PALETTE_NIGHT_FROM = 19,
    PALETTE_NIGHT_UNTIL = 7
};

typedef struct Palette {
    Color bg;
    Color ink;
    Color mute;
    Color key;
    Color faint;
    Color acc;
    Color sel_bg;
    Color sel_ink;
    Color sel_mute;
} Palette;

const Palette *palette_of(PaletteKind kind);
PaletteKind palette_for_hour(PaletteKind choice, int hour);
