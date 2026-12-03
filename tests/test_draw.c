#include <stdio.h>

#include "fosios/draw.h"
#include "gfx/color.h"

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
    check_color("none keeps the background", draw_fade(0x0000, 0xFFFF, 0), 0x0000);
    check_color("opaque takes the colour", draw_fade(0x0000, 0xFFFF, DRAW_OPAQUE), 0xFFFF);
    check_color("half mixes", draw_fade(0x0000, 0xFFFF, 128), color_blend(0x0000, 0xFFFF, 8));
    check_color("a quarter is still a mix", draw_fade(0x0000, 0xFFFF, 64),
                color_blend(0x0000, 0xFFFF, 4));
    if (draw_alpha(DRAW_OPAQUE) != COLOR_ALPHA_OPAQUE || draw_alpha(0) != 0) {
        printf("FAIL draw_alpha ends\n");
        failures++;
    }
    if (failures != 0) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("ok\n");
    return 0;
}
