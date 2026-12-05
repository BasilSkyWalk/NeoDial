#include "neodial/bt_menu.h"

#include <stddef.h>

#include "core/string_builder.h"

static const char BACK[] = "\xE2\x80\xB9 Back";

static void put(char *buffer, size_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text != NULL ? text : "");
}

static bool same_device(const HalBluetoothDevice *first, const HalBluetoothDevice *second)
{
    for (int index = 0; index < HAL_BLUETOOTH_ADDRESS_SIZE; index++) {
        if (first->address[index] != second->address[index]) {
            return false;
        }
    }
    return true;
}

static int saved_index(const BluetoothLink *link, const HalBluetoothDevice *device)
{
    for (int index = 0; index < link->saved.count; index++) {
        if (same_device(&link->saved.devices[index], device)) {
            return index;
        }
    }
    return -1;
}

static void add(BtMenu *menu, BtRowKind kind, int index)
{
    if (menu->count < BT_MENU_ROWS) {
        menu->rows[menu->count++] = (BtRow){kind, (uint8_t)index};
    }
}

void bt_menu_build(BtMenu *menu, BluetoothLink *link, const HalBluetoothStatus *status)
{
    menu->link = link;
    menu->status = status;
    menu->count = 0;
    add(menu, BT_ROW_BACK, 0);
    add(menu, BT_ROW_POWER, 0);
    if (!link->saved.enabled) {
        return;
    }
    for (int index = 0; index < link->saved.count; index++) {
        add(menu, BT_ROW_SAVED, index);
    }
    add(menu, BT_ROW_SEARCH, 0);
    if (link->connected) {
        return;
    }
    for (int index = 0; index < status->device_count; index++) {
        if (!bluetooth_link_knows(link, &status->devices[index])) {
            add(menu, BT_ROW_FOUND, index);
        }
    }
}

static const HalBluetoothDevice *row_device(const BtMenu *menu, BtRow row)
{
    if (row.kind == BT_ROW_SAVED) {
        return &menu->link->saved.devices[row.index];
    }
    return row.kind == BT_ROW_FOUND ? &menu->status->devices[row.index] : NULL;
}

int bt_menu_rebuild(BtMenu *menu, int selected)
{
    bool had = selected >= 0 && selected < menu->count;
    BtRow before = had ? menu->rows[selected] : (BtRow){BT_ROW_BACK, 0};
    const HalBluetoothDevice *device = had ? row_device(menu, before) : NULL;
    HalBluetoothDevice kept = device != NULL ? *device : (HalBluetoothDevice){0};
    bt_menu_build(menu, menu->link, menu->status);
    for (int index = 0; had && index < menu->count; index++) {
        const HalBluetoothDevice *now = row_device(menu, menu->rows[index]);
        bool same = device != NULL ? now != NULL && same_device(now, &kept)
                                   : menu->rows[index].kind == before.kind;
        if (same) {
            return index;
        }
    }
    return selected < menu->count ? selected : menu->count - 1;
}

static const char *saved_value(const BtMenu *menu, int index)
{
    switch (bluetooth_link_device_state(menu->link, index)) {
    case BLUETOOTH_DEVICE_PLAYING:
        return "Playing";
    case BLUETOOTH_DEVICE_CONNECTED:
        return "Connected";
    case BLUETOOTH_DEVICE_CONNECTING:
        return "Connecting\xE2\x80\xA6";
    case BLUETOOTH_DEVICE_IDLE:
        break;
    }
    return bluetooth_link_nearby(menu->link, index) ? "Nearby" : NULL;
}

static const char *found_value(const BtMenu *menu, const HalBluetoothDevice *device)
{
    if (!menu->pairing || !same_device(device, &menu->paired)) {
        return NULL;
    }
    const BluetoothLink *link = menu->link;
    bool trying = link->attempting || link->has_target || link->paired_seen;
    return trying ? "Connecting\xE2\x80\xA6" : "Didn't connect";
}

bool bt_menu_row(void *context, int index, ListRow *row)
{
    const BtMenu *menu = context;
    if (index < 0 || index >= menu->count) {
        return false;
    }
    BtRow entry = menu->rows[index];
    const BluetoothLink *link = menu->link;
    switch (entry.kind) {
    case BT_ROW_BACK:
        put(row->title, sizeof row->title, BACK);
        break;
    case BT_ROW_POWER:
        put(row->title, sizeof row->title, "Bluetooth");
        put(row->value, sizeof row->value, link->saved.enabled ? "On" : "Off");
        break;
    case BT_ROW_SAVED:
        put(row->title, sizeof row->title, link->saved.devices[entry.index].name);
        put(row->value, sizeof row->value, saved_value(menu, entry.index));
        row->marked =
            link->connected && same_device(&link->linked, &link->saved.devices[entry.index]);
        break;
    case BT_ROW_SEARCH:
        put(row->title, sizeof row->title, "Pair new device");
        put(row->value, sizeof row->value,
            bluetooth_link_searching(link) ? "Searching\xE2\x80\xA6" : NULL);
        break;
    case BT_ROW_FOUND: {
        const HalBluetoothDevice *device = &menu->status->devices[entry.index];
        put(row->title, sizeof row->title, device->name);
        put(row->value, sizeof row->value, found_value(menu, device));
        row->dim = true;
        break;
    }
    }
    return true;
}

BtPress bt_menu_press(BtMenu *menu, int index, uint32_t now_ms)
{
    if (index < 0 || index >= menu->count) {
        return BT_PRESS_STAY;
    }
    BtRow entry = menu->rows[index];
    BluetoothLink *link = menu->link;
    if (entry.kind != BT_ROW_FOUND) {
        menu->pairing = false;
    }
    switch (entry.kind) {
    case BT_ROW_BACK:
        return BT_PRESS_BACK;
    case BT_ROW_POWER:
        bluetooth_link_set_enabled(link, !link->saved.enabled, now_ms);
        break;
    case BT_ROW_SAVED:
        menu->chosen = link->saved.devices[entry.index];
        return BT_PRESS_OPEN_DEVICE;
    case BT_ROW_SEARCH:
        bluetooth_link_search(link, now_ms);
        break;
    case BT_ROW_FOUND:
        menu->paired = menu->status->devices[entry.index];
        menu->pairing = true;
        bluetooth_link_pair(link, &menu->paired, now_ms);
        break;
    }
    return BT_PRESS_STAY;
}

static const char *saved_hint(const BtMenu *menu, int index)
{
    switch (bluetooth_link_device_state(menu->link, index)) {
    case BLUETOOTH_DEVICE_PLAYING:
    case BLUETOOTH_DEVICE_CONNECTED:
        return "OK TO DISCONNECT OR FORGET";
    case BLUETOOTH_DEVICE_CONNECTING:
    case BLUETOOTH_DEVICE_IDLE:
        break;
    }
    return "OK TO CONNECT OR FORGET";
}

const char *bt_menu_hint(const BtMenu *menu, int index)
{
    if (index < 0 || index >= menu->count) {
        return "HOLD OK FOR HOME";
    }
    BtRow entry = menu->rows[index];
    switch (entry.kind) {
    case BT_ROW_BACK:
        return "OK GOES BACK \xC2\xB7 HOLD OK FOR HOME";
    case BT_ROW_POWER:
        return menu->link->saved.enabled ? "OK TURNS IT OFF" : "OK TURNS IT ON";
    case BT_ROW_SAVED:
        return saved_hint(menu, entry.index);
    case BT_ROW_SEARCH:
        return "OK SEARCHES FOR HEADPHONES";
    case BT_ROW_FOUND:
        return "OK PAIRS";
    }
    return "HOLD OK FOR HOME";
}

static bool chosen_connected(const BtMenu *menu)
{
    const BluetoothLink *link = menu->link;
    return link->connected && same_device(&link->linked, &menu->chosen);
}

bool bt_device_row(void *context, int index, ListRow *row)
{
    const BtMenu *menu = context;
    switch (index) {
    case 0:
        put(row->title, sizeof row->title, BACK);
        return true;
    case 1:
        put(row->title, sizeof row->title, chosen_connected(menu) ? "Disconnect" : "Connect");
        return true;
    case 2:
        put(row->title, sizeof row->title, "Forget");
        return true;
    default:
        return false;
    }
}

BtPress bt_device_press(BtMenu *menu, int index, uint32_t now_ms)
{
    BluetoothLink *link = menu->link;
    int saved = saved_index(link, &menu->chosen);
    if (index == 1 && saved >= 0) {
        menu->pairing = false;
        bluetooth_link_choose(link, saved, now_ms);
    } else if (index == 2 && saved >= 0) {
        bluetooth_link_forget(link, saved);
    } else if (index != 0) {
        return BT_PRESS_STAY;
    }
    return BT_PRESS_BACK;
}

const char *bt_device_hint(const BtMenu *menu, int index)
{
    switch (index) {
    case 1:
        return chosen_connected(menu) ? "OK DISCONNECTS" : "OK CONNECTS";
    case 2:
        return "OK FORGETS THIS DEVICE";
    default:
        return "OK GOES BACK \xC2\xB7 HOLD OK FOR HOME";
    }
}
