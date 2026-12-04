#include "fosios/bt_probe.h"

bool bt_probe_built(void)
{
    return true;
}

void bt_probe_start(BtProbe *probe, uint32_t now_ms)
{
    *probe = (BtProbe){.running = true, .started_ms = now_ms};
    hal_bluetooth_set_power(true);
}

void bt_probe_step(BtProbe *probe, uint32_t now_ms)
{
    (void)now_ms;
    if (!probe->running) {
        return;
    }
    hal_bluetooth_service();
    if (!probe->scanned && hal_bluetooth_status()->state == HAL_BLUETOOTH_READY) {
        hal_bluetooth_scan();
        probe->scanned = true;
    }
}

void bt_probe_stop(BtProbe *probe)
{
    if (probe->running) {
        hal_bluetooth_set_power(false);
    }
    probe->running = false;
}

const HalBluetoothStatus *bt_probe_status(void)
{
    return hal_bluetooth_status();
}
