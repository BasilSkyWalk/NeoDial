#include <stdio.h>

#include "neodial/palette.h"

static int failures;

static void check_color(const char *name, Color actual, Color expected)
{
    if (actual != expected) {
        printf("FAIL %s: expected 0x%04X, got 0x%04X\n", name, (unsigned)expected,
               (unsigned)actual);
        failures++;
    }
}

int main(void)
{
    const Palette *paper = palette_of(PALETTE_PAPER);
    const Palette *ink = palette_of(PALETTE_INK);
    check_color("paper bg", paper->bg, COLOR_RGB(0xEC, 0xE8, 0xDF));
    check_color("paper accent", paper->acc, COLOR_RGB(0xE4, 0x57, 0x2E));
    check_color("ink bg", ink->bg, COLOR_RGB(0x15, 0x14, 0x12));
    check_color("ink accent", ink->acc, COLOR_RGB(0xF0, 0x64, 0x3A));
    check_color("ink text is paper bg", ink->ink, paper->bg);
    check_color("paper key", paper->key, COLOR_RGB(0x3D, 0x3A, 0x35));
    check_color("ink key", ink->key, COLOR_RGB(0xC2, 0xBD, 0xB3));
    check_color("unknown kind is paper", palette_of((PaletteKind)99)->bg, paper->bg);
    check_color("auto at night", palette_of(palette_for_hour(PALETTE_AUTO, 22))->bg, ink->bg);
    check_color("auto before dawn", palette_of(palette_for_hour(PALETTE_AUTO, 3))->bg, ink->bg);
    check_color("auto in the morning", palette_of(palette_for_hour(PALETTE_AUTO, 7))->bg,
                paper->bg);
    check_color("auto at six", palette_of(palette_for_hour(PALETTE_AUTO, 18))->bg, paper->bg);
    check_color("auto with no clock", palette_of(palette_for_hour(PALETTE_AUTO, -1))->bg,
                paper->bg);
    check_color("ink stays ink", palette_of(palette_for_hour(PALETTE_INK, 12))->bg, ink->bg);
    check_color("paper stays paper", palette_of(palette_for_hour(PALETTE_PAPER, 23))->bg,
                paper->bg);
    if (failures != 0) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("ok\n");
    return 0;
}
