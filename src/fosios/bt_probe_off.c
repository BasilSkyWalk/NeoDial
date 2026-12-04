#include "fosios/bt_probe.h"

#include <stddef.h>

bool bt_probe_built(void)
{
    return false;
}

void bt_probe_start(BtProbe *probe, uint32_t now_ms)
{
    (void)now_ms;
    *probe = (BtProbe){.running = false};
}

void bt_probe_step(BtProbe *probe, uint32_t now_ms)
{
    (void)probe;
    (void)now_ms;
}

void bt_probe_stop(BtProbe *probe)
{
    probe->running = false;
}

const HalBluetoothStatus *bt_probe_status(void)
{
    return NULL;
}
