#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "core/string_builder.h"
#include "core/wall_clock.h"
#include "neodial/row_list.h"

typedef enum ClockField {
    CLOCK_HOUR,
    CLOCK_MINUTE,
    CLOCK_DAY,
    CLOCK_MONTH,
    CLOCK_YEAR,
    CLOCK_FIELD_COUNT
} ClockField;

enum {
    CLOCK_SETUP_FIRST_YEAR = 2024,
    CLOCK_SETUP_UNSET_YEAR = 2026,
    CLOCK_SETUP_ROWS = CLOCK_FIELD_COUNT + 1
};

typedef struct ClockSetup {
    int values[CLOCK_FIELD_COUNT];
    int field;
    bool editing;
    bool twelve_hour;
} ClockSetup;

void clock_setup_load(ClockSetup *setup, const WallCivil *civil);
const char *clock_setup_hint(const ClockSetup *setup, int index);
void clock_setup_store(const ClockSetup *setup, WallCivil *civil);
void clock_setup_turn(ClockSetup *setup, int direction);
bool clock_setup_row(void *context, int index, ListRow *row);
void clock_setup_time_text(StringBuilder *builder, int hour, int minute, bool twelve_hour);
void clock_setup_summary(const WallCivil *civil, bool twelve_hour, char *buffer, uint32_t capacity);
