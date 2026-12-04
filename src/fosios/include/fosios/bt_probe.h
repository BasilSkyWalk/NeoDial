#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fosios/palette.h"
#include "gfx/canvas.h"
#include "hal/bluetooth.h"

enum {
    BT_PROBE_LINES = 13,
    BT_PROBE_LINE_BYTES = 48,
    BT_PROBE_HEX_PER_LINE = 6,
    BT_PROBE_EVENTS_SHOWN = 8,
    BT_PROBE_DEVICES_SHOWN = 3,
    BT_PROBE_REDRAW_MS = 250
};

typedef struct BtProbe {
    bool running;
    bool scanned;
    uint32_t started_ms;
} BtProbe;

typedef struct BtProbeText {
    char lines[BT_PROBE_LINES][BT_PROBE_LINE_BYTES];
    int count;
} BtProbeText;

bool bt_probe_built(void);
void bt_probe_start(BtProbe *probe, uint32_t now_ms);
void bt_probe_step(BtProbe *probe, uint32_t now_ms);
void bt_probe_stop(BtProbe *probe);
const HalBluetoothStatus *bt_probe_status(void);
void bt_probe_describe(const BtProbe *probe, const HalBluetoothStatus *status, uint32_t now_ms,
                       BtProbeText *text);
void bt_probe_draw(Canvas *canvas, const Palette *palette, const BtProbeText *text,
                   int battery_percent);
