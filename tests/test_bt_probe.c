#include <string.h>

#include "check.h"
#include "fosios/bt_probe.h"

static void a_quiet_module_says_so(void)
{
    BtProbe probe = {.running = true, .started_ms = 1000};
    HalBluetoothStatus status = {.state = HAL_BLUETOOTH_NO_REPLY};
    BtProbeText text;
    bt_probe_describe(&probe, &status, 6500, &text);
    CHECK(strcmp(text.lines[0], "MODULE  No reply") == 0);
    CHECK(strcmp(text.lines[1], "TIME  5 s") == 0);
    CHECK(strcmp(text.lines[2], "BYTES 0  FRAMES 0  LOST 0") == 0);
    CHECK(strcmp(text.lines[3], "VERSION  -") == 0);
    CHECK(strcmp(text.lines[4], "IN  nothing yet") == 0);
    CHECK(strcmp(text.lines[5], "EVENTS  none") == 0);
    CHECK(strcmp(text.lines[6], "FOUND  0") == 0);
    CHECK_EQUAL(7, text.count);
}

static void replies_show_as_hex_and_text(void)
{
    BtProbe probe = {.running = true, .started_ms = 0};
    HalBluetoothStatus status = {.state = HAL_BLUETOOTH_SCANNING, .version = '3'};
    const char reply[] = "CR3\r\nCS0Buds";
    status.link.received = 12;
    status.link.frames = 2;
    status.link.recent_length = 12;
    memcpy(status.link.recent, reply, 12);
    status.link.event_count = 1;
    status.link.events[0][0] = 'R';
    status.link.events[0][1] = '3';
    status.device_count = 1;
    strcpy(status.devices[0].name, "Buds");
    BtProbeText text;
    bt_probe_describe(&probe, &status, 0, &text);
    CHECK(strcmp(text.lines[0], "MODULE  Scanning") == 0);
    CHECK(strcmp(text.lines[3], "VERSION  3") == 0);
    CHECK(strcmp(text.lines[4], "IN  43 52 33 0D 0A 43") == 0);
    CHECK(strcmp(text.lines[5], "    53 30 42 75 64 73") == 0);
    CHECK(strcmp(text.lines[6], "AS TEXT  CR3..CS0Buds") == 0);
    CHECK(strcmp(text.lines[7], "EVENTS  CR3") == 0);
    CHECK(strcmp(text.lines[8], "FOUND  1") == 0);
    CHECK(strcmp(text.lines[9], "  Buds") == 0);
}

static void a_build_without_the_probe_says_so(void)
{
    BtProbe probe = {.running = false};
    BtProbeText text;
    bt_probe_describe(&probe, NULL, 0, &text);
    CHECK_EQUAL(1, text.count);
    CHECK(strcmp(text.lines[0], "Not in this build") == 0);
}

int main(void)
{
    CHECK_RUN(a_quiet_module_says_so, replies_show_as_hex_and_text,
              a_build_without_the_probe_says_so);
}
