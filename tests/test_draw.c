#include <stdio.h>

#include "gfx/color.h"
#include "neodial/draw.h"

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
    static Color pixels[16 * 16];
    Canvas canvas = canvas_make(pixels, (Rect){0, 0, 16, 16});
    draw_pointer_right(&canvas, (Point){7, 8}, 7, 0xFFFF);
    check_color("the right pointer's tip is a single pixel", canvas_pixel_at(&canvas, 7, 7),
                0x0000);
    check_color("the right pointer's tip is where it was asked", canvas_pixel_at(&canvas, 7, 8),
                0xFFFF);
    check_color("the right pointer's base is at the left", canvas_pixel_at(&canvas, 0, 1), 0xFFFF);
    if (failures != 0) {
        printf("%d failure(s)\n", failures);
        return 1;
    }
    printf("ok\n");
    return 0;
}
