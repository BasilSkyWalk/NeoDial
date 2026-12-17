#include "neodial/palette.h"

#include <stdbool.h>

static const Palette PALETTES[PALETTE_AUTO] = {
    [PALETTE_PAPER] =
        {
            .bg = COLOR_RGB(0xEC, 0xE8, 0xDF),
            .ink = COLOR_RGB(0x1C, 0x1B, 0x19),
            .mute = COLOR_RGB(0x66, 0x61, 0x5A),
            .key = COLOR_RGB(0x3D, 0x3A, 0x35),
            .faint = COLOR_RGB(0xCB, 0xC5, 0xB8),
            .acc = COLOR_RGB(0xE4, 0x57, 0x2E),
            .sel_bg = COLOR_RGB(0x1C, 0x1B, 0x19),
            .sel_ink = COLOR_RGB(0xEC, 0xE8, 0xDF),
            .sel_mute = COLOR_RGB(0xB9, 0xB3, 0xA7),
        },
    [PALETTE_INK] =
        {
            .bg = COLOR_RGB(0x15, 0x14, 0x12),
            .ink = COLOR_RGB(0xEC, 0xE8, 0xDF),
            .mute = COLOR_RGB(0x95, 0x8F, 0x84),
            .key = COLOR_RGB(0xC2, 0xBD, 0xB3),
            .faint = COLOR_RGB(0x38, 0x35, 0x2F),
            .acc = COLOR_RGB(0xF0, 0x64, 0x3A),
            .sel_bg = COLOR_RGB(0xEC, 0xE8, 0xDF),
            .sel_ink = COLOR_RGB(0x15, 0x14, 0x12),
            .sel_mute = COLOR_RGB(0x5E, 0x59, 0x4F),
        },
};

const Palette *palette_of(PaletteKind kind)
{
    return &PALETTES[kind == PALETTE_INK ? PALETTE_INK : PALETTE_PAPER];
}

PaletteKind palette_for_hour(PaletteKind choice, int hour)
{
    if (choice != PALETTE_AUTO) {
        return choice;
    }
    bool night = hour >= PALETTE_NIGHT_FROM || (hour >= 0 && hour < PALETTE_NIGHT_UNTIL);
    return night ? PALETTE_INK : PALETTE_PAPER;
}
