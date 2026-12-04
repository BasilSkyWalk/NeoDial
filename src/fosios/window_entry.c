#include "core/resident.h"
#include "fosios/window.h"
#include "fosios/window_fonts.h"

#ifdef FOSIOS_WINDOW_SECTIONS
#define WINDOW_TABLE NOW_PLAYING_FACES
#else
#define WINDOW_TABLE FOSIOS_WINDOW
#endif

extern const FosiosWindow WINDOW_TABLE;

ECHO_NP_FACES_ENTRY const FosiosWindow WINDOW_TABLE = {
    .medium_15 = &WINDOW_FONT_MEDIUM_15,
    .medium_24 = &WINDOW_FONT_MEDIUM_24,
};
