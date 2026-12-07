#include "neodial/clock_setup.h"

enum {
    MONTH_LETTERS = 3,
    NOON = 12
};

static const char BACK[] = "\xE2\x80\xB9 Back";
static const char FIELD_NAMES[CLOCK_FIELD_COUNT][8] = {"Hour", "Minute", "Day", "Month", "Year"};
static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
static const uint8_t FIRST[CLOCK_YEAR] = {0, 0, 1, 1};
static const uint8_t LAST[CLOCK_YEAR] = {23, 59, 31, 12};

void clock_setup_load(ClockSetup *setup, const WallCivil *civil)
{
    setup->values[CLOCK_HOUR] = civil->hour;
    setup->values[CLOCK_MINUTE] = civil->minute;
    setup->values[CLOCK_DAY] = civil->day;
    setup->values[CLOCK_MONTH] = civil->month;
    setup->values[CLOCK_YEAR] = civil->year;
}

void clock_setup_store(const ClockSetup *setup, WallCivil *civil)
{
    civil->hour = (uint8_t)setup->values[CLOCK_HOUR];
    civil->minute = (uint8_t)setup->values[CLOCK_MINUTE];
    civil->day = (uint8_t)setup->values[CLOCK_DAY];
    civil->month = (uint8_t)setup->values[CLOCK_MONTH];
    civil->year = (uint16_t)setup->values[CLOCK_YEAR];
}

static int month_days(const ClockSetup *setup)
{
    uint32_t year = (uint32_t)setup->values[CLOCK_YEAR];
    uint32_t month = (uint32_t)setup->values[CLOCK_MONTH];
    return (int)(wall_clock_days_from_civil(year + month / 12, month % 12 + 1, 1) -
                 wall_clock_days_from_civil(year, month, 1));
}

void clock_setup_turn(ClockSetup *setup, int direction)
{
    int field = setup->field;
    int first = field == CLOCK_YEAR ? CLOCK_SETUP_FIRST_YEAR : FIRST[field];
    int last = field == CLOCK_YEAR  ? WALL_CLOCK_LAST_YEAR
               : field == CLOCK_DAY ? month_days(setup)
                                    : LAST[field];
    int value = setup->values[field] + direction;
    setup->values[field] = value > last ? first : value < first ? last : value;
    int days = month_days(setup);
    if (setup->values[CLOCK_DAY] > days) {
        setup->values[CLOCK_DAY] = days;
    }
}

static void two_digits(StringBuilder *builder, int value)
{
    string_builder_append_char(builder, (char)('0' + value / 10));
    string_builder_append_char(builder, (char)('0' + value % 10));
}

static void hour_text(StringBuilder *builder, int hour, bool twelve_hour)
{
    if (twelve_hour) {
        string_builder_append_unsigned(builder, (uint32_t)((hour + NOON - 1) % NOON + 1));
    } else {
        two_digits(builder, hour);
    }
}

static void half_text(StringBuilder *builder, int hour, bool twelve_hour)
{
    if (twelve_hour) {
        string_builder_append(builder, hour < NOON ? " AM" : " PM");
    }
}

static void month_text(StringBuilder *builder, int month)
{
    for (int letter = 0; letter < MONTH_LETTERS; letter++) {
        string_builder_append_char(builder, MONTHS[(month - 1) * MONTH_LETTERS + letter]);
    }
}

void clock_setup_time_text(StringBuilder *builder, int hour, int minute, bool twelve_hour)
{
    hour_text(builder, hour, twelve_hour);
    string_builder_append_char(builder, ':');
    two_digits(builder, minute);
    half_text(builder, hour, twelve_hour);
}

void clock_setup_summary(const WallCivil *civil, bool twelve_hour, char *buffer, uint32_t capacity)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    if (civil == NULL) {
        string_builder_append(&builder, "Not set");
        return;
    }
    string_builder_append_unsigned(&builder, civil->day);
    string_builder_append_char(&builder, ' ');
    month_text(&builder, civil->month);
    string_builder_append(&builder, " \xC2\xB7 ");
    clock_setup_time_text(&builder, civil->hour, civil->minute, twelve_hour);
}

bool clock_setup_row(void *context, int index, ListRow *row)
{
    const ClockSetup *setup = context;
    if (index < 0 || index >= CLOCK_SETUP_ROWS) {
        return false;
    }
    StringBuilder title = string_builder_make(row->title, sizeof row->title);
    if (index == 0) {
        string_builder_append(&title, BACK);
        return true;
    }
    index--;
    string_builder_append(&title, FIELD_NAMES[index]);
    StringBuilder value = string_builder_make(row->value, sizeof row->value);
    bool editing = setup->editing && index == setup->field;
    if (editing) {
        string_builder_append(&value, "< ");
    }
    int number = setup->values[index];
    if (index == CLOCK_HOUR) {
        hour_text(&value, number, setup->twelve_hour);
        half_text(&value, number, setup->twelve_hour);
    } else if (index == CLOCK_MINUTE) {
        two_digits(&value, number);
    } else if (index == CLOCK_MONTH) {
        month_text(&value, number);
    } else {
        string_builder_append_unsigned(&value, (uint32_t)number);
    }
    if (editing) {
        string_builder_append(&value, " >");
    }
    return true;
}

const char *clock_setup_hint(const ClockSetup *setup, int index)
{
    if (index == 0) {
        return "OK GOES BACK \xC2\xB7 HOLD OK FOR HOME";
    }
    return setup->editing ? "TURN TO CHANGE \xC2\xB7 OK SETS"
                          : "OK CHANGES \xC2\xB7 HOLD OK FOR HOME";
}
