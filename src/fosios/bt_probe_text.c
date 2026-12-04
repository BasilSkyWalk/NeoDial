#include "core/string_builder.h"
#include "fosios/bt_probe.h"
#include "fosios/chrome.h"
#include "fosios/draw.h"
#include "fosios/fonts.h"

enum {
    MILLISECONDS_PER_SECOND = 1000,
    FIRST_PRINTABLE = 0x20,
    LAST_PRINTABLE = 0x7E,
    FIRST_BASELINE = 50,
    LINE_GAP = 18,
    HINT_CENTRE = 120,
    HINT_BASELINE = 306
};

static const char *const STATE_NAMES[] = {
    [HAL_BLUETOOTH_OFF] = "Off",
    [HAL_BLUETOOTH_STARTING] = "Starting",
    [HAL_BLUETOOTH_NO_REPLY] = "No reply",
    [HAL_BLUETOOTH_READY] = "Ready",
    [HAL_BLUETOOTH_SCANNING] = "Scanning",
    [HAL_BLUETOOTH_CONNECTING] = "Connecting",
    [HAL_BLUETOOTH_CONNECTED] = "Connected",
};

static const char HEX_DIGITS[] = "0123456789ABCDEF";

static StringBuilder next_line(BtProbeText *text)
{
    char *line = text->lines[text->count++];
    return string_builder_make(line, BT_PROBE_LINE_BYTES);
}

static void state_line(BtProbeText *text, const HalBluetoothStatus *status)
{
    StringBuilder line = next_line(text);
    string_builder_append(&line, "MODULE  ");
    unsigned state = (unsigned)status->state;
    string_builder_append(
        &line, state < sizeof STATE_NAMES / sizeof STATE_NAMES[0] ? STATE_NAMES[state] : "?");
}

static void time_line(BtProbeText *text, const BtProbe *probe, uint32_t now_ms)
{
    StringBuilder line = next_line(text);
    string_builder_append(&line, "TIME  ");
    string_builder_append_unsigned(&line, (now_ms - probe->started_ms) / MILLISECONDS_PER_SECOND);
    string_builder_append(&line, probe->running ? " s" : " s, stopped");
}

static void count_line(BtProbeText *text, const HalBluetoothLink *link)
{
    StringBuilder line = next_line(text);
    string_builder_append(&line, "BYTES ");
    string_builder_append_unsigned(&line, link->received);
    string_builder_append(&line, "  FRAMES ");
    string_builder_append_unsigned(&line, link->frames);
    string_builder_append(&line, "  LOST ");
    string_builder_append_unsigned(&line, link->overruns);
}

static void version_line(BtProbeText *text, const HalBluetoothStatus *status)
{
    StringBuilder line = next_line(text);
    string_builder_append(&line, "VERSION  ");
    if ((unsigned char)status->version >= FIRST_PRINTABLE &&
        (unsigned char)status->version <= LAST_PRINTABLE) {
        string_builder_append_char(&line, status->version);
    } else {
        string_builder_append_char(&line, '-');
    }
}

static void hex_lines(BtProbeText *text, const HalBluetoothLink *link)
{
    if (link->recent_length == 0) {
        StringBuilder line = next_line(text);
        string_builder_append(&line, "IN  nothing yet");
        return;
    }
    for (int start = 0; start < link->recent_length; start += BT_PROBE_HEX_PER_LINE) {
        StringBuilder line = next_line(text);
        string_builder_append(&line, start == 0 ? "IN " : "   ");
        for (int index = start;
             index < link->recent_length && index < start + BT_PROBE_HEX_PER_LINE; index++) {
            uint8_t byte = link->recent[index];
            string_builder_append_char(&line, ' ');
            string_builder_append_char(&line, HEX_DIGITS[byte >> 4]);
            string_builder_append_char(&line, HEX_DIGITS[byte & 0x0F]);
        }
    }
    StringBuilder line = next_line(text);
    string_builder_append(&line, "AS TEXT  ");
    for (int index = 0; index < link->recent_length; index++) {
        uint8_t byte = link->recent[index];
        string_builder_append_char(
            &line, byte >= FIRST_PRINTABLE && byte <= LAST_PRINTABLE ? (char)byte : '.');
    }
}

static void event_line(BtProbeText *text, const HalBluetoothLink *link)
{
    StringBuilder line = next_line(text);
    string_builder_append(&line, "EVENTS ");
    if (link->event_count == 0) {
        string_builder_append(&line, " none");
        return;
    }
    int first =
        link->event_count > BT_PROBE_EVENTS_SHOWN ? link->event_count - BT_PROBE_EVENTS_SHOWN : 0;
    for (int index = first; index < link->event_count; index++) {
        string_builder_append_char(&line, ' ');
        string_builder_append_char(&line, 'C');
        string_builder_append_char(&line, link->events[index][0]);
        string_builder_append_char(&line, link->events[index][1]);
    }
}

static void device_lines(BtProbeText *text, const HalBluetoothStatus *status)
{
    StringBuilder line = next_line(text);
    string_builder_append(&line, "FOUND  ");
    string_builder_append_unsigned(&line, status->device_count);
    for (int index = 0; index < status->device_count && index < BT_PROBE_DEVICES_SHOWN; index++) {
        StringBuilder name = next_line(text);
        string_builder_append(&name, "  ");
        const char *device = status->devices[index].name;
        string_builder_append(&name, device[0] != '\0' ? device : "(no name)");
    }
}

void bt_probe_describe(const BtProbe *probe, const HalBluetoothStatus *status, uint32_t now_ms,
                       BtProbeText *text)
{
    text->count = 0;
    if (status == NULL) {
        StringBuilder line = next_line(text);
        string_builder_append(&line, "Not in this build");
        return;
    }
    state_line(text, status);
    time_line(text, probe, now_ms);
    count_line(text, &status->link);
    version_line(text, status);
    hex_lines(text, &status->link);
    event_line(text, &status->link);
    device_lines(text, status);
}

void bt_probe_draw(Canvas *canvas, const Palette *palette, const BtProbeText *text,
                   int battery_percent)
{
    canvas_clear(canvas, palette->bg);
    chrome_status(canvas, palette, "BLUETOOTH TEST", battery_percent);
    DrawText style = {.font = &FONT_FOSIOS_REGULAR_12, .color = palette->ink, .max_width = 216};
    for (int index = 0; index < text->count; index++) {
        draw_text(canvas, style, (Point){12, FIRST_BASELINE + index * LINE_GAP},
                  text->lines[index]);
    }
    DrawText hint = {.font = &FONT_FOSIOS_REGULAR_11, .color = palette->mute, .align = DRAW_CENTER};
    draw_text(canvas, hint, (Point){HINT_CENTRE, HINT_BASELINE},
              "OK RESTARTS \xC2\xB7 HOLD OK FOR HOME");
}
