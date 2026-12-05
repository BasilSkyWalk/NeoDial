#include "core/resident.h"
#include "neodial/window.h"
#include "neodial/window_fonts.h"

#ifdef NEODIAL_WINDOW_SECTIONS
#define WINDOW_TABLE NOW_PLAYING_FACES
#else
#define WINDOW_TABLE NEODIAL_WINDOW
#endif

extern const NeoDialWindow WINDOW_TABLE;

ECHO_NP_FACES_ENTRY const NeoDialWindow WINDOW_TABLE = {
    .medium_15 = &WINDOW_FONT_MEDIUM_15,
    .medium_24 = &WINDOW_FONT_MEDIUM_24,
};
