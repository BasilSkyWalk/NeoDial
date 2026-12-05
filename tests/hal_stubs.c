#include "hal/audio.h"
#include "hal/bluetooth.h"
#include "hal/clock.h"
#include "hal/display.h"
#include "hal/storage.h"
#include "hal/system.h"

bool hal_file_open(HalFile *file, const char *path)
{
    (void)file;
    (void)path;
    return false;
}

bool hal_file_read(HalFile file, uint32_t offset, void *buffer, uint32_t length)
{
    (void)file;
    (void)offset;
    (void)buffer;
    (void)length;
    return false;
}

void hal_file_close(HalFile *file)
{
    (void)file;
}

bool hal_file_write_at(const char *path, uint32_t offset, const void *bytes, uint32_t length)
{
    (void)path;
    (void)offset;
    (void)bytes;
    (void)length;
    return false;
}

HalReserveResult hal_file_reserve(const char *path, uint32_t size)
{
    (void)path;
    (void)size;
    return HAL_RESERVE_FAILED;
}

HalReserveResult hal_file_grow(const char *path, uint32_t size)
{
    (void)path;
    (void)size;
    return HAL_RESERVE_FAILED;
}

bool hal_file_write(const char *path, const void *bytes, uint32_t length)
{
    (void)path;
    (void)bytes;
    (void)length;
    return false;
}

void hal_audio_set_equalizer(const EqualizerCurve *curve)
{
    (void)curve;
}

void hal_audio_set_gain(HalAudioGain gain)
{
    (void)gain;
}

void hal_audio_set_filter(uint8_t filter)
{
    (void)filter;
}

void hal_audio_set_balance(uint8_t balance)
{
    (void)balance;
}

void hal_audio_set_output(HalAudioOutput output)
{
    (void)output;
}

void hal_audio_set_bluetooth_level(HalAudioBluetoothLevel level)
{
    (void)level;
}

void hal_audio_set_replay_gain_mode(HalReplayGain mode)
{
    (void)mode;
}

void hal_display_set_brightness(uint8_t level)
{
    (void)level;
}

void hal_system_set_usb_mode(HalUsbMode mode)
{
    (void)mode;
}

void hal_system_set_dac_volume(uint8_t level)
{
    (void)level;
}

void hal_system_set_usb_prompt(bool ask)
{
    (void)ask;
}

uint32_t hal_clock_milliseconds(void)
{
    return 0;
}

bool hal_audio_play(const char *path, uint32_t start_ms, uint32_t token)
{
    (void)path;
    (void)start_ms;
    (void)token;
    return false;
}

bool hal_audio_queue_next(const char *path, uint32_t token)
{
    (void)path;
    (void)token;
    return false;
}

void hal_audio_pause(void)
{
}

void hal_audio_resume(void)
{
}

void hal_audio_seek(uint32_t position_ms)
{
    (void)position_ms;
}

void hal_audio_set_volume(uint8_t level)
{
    (void)level;
}

void hal_audio_set_replay_gain(int8_t track_half_db, int8_t album_half_db, bool album_known)
{
    (void)track_half_db;
    (void)album_half_db;
    (void)album_known;
}

HalAudioStatus hal_audio_status(void)
{
    return (HalAudioStatus){0};
}

HalAudioJack hal_audio_jack(void)
{
    return (HalAudioJack)0;
}

HalAudioRefusal hal_audio_refusal(void)
{
    return (HalAudioRefusal){0};
}

static uint32_t scene_wipes;

void stub_wipe_scene(void);

void stub_wipe_scene(void)
{
    scene_wipes++;
}

uint32_t hal_system_scene_wipes(void)
{
    return scene_wipes;
}

const char *hal_system_version(void)
{
    return "1.0.0";
}

static HalBluetoothStatus bluetooth;

HalBluetoothStatus *stub_bluetooth(void);

HalBluetoothStatus *stub_bluetooth(void)
{
    return &bluetooth;
}

void hal_bluetooth_set_power(bool on)
{
    bluetooth.state = on ? HAL_BLUETOOTH_STARTING : HAL_BLUETOOTH_OFF;
}

void hal_bluetooth_scan(void)
{
    bluetooth.state = HAL_BLUETOOTH_SCANNING;
}

void hal_bluetooth_stop_scan(void)
{
}

void hal_bluetooth_connect(const HalBluetoothDevice *device)
{
    bluetooth.connected = *device;
    bluetooth.state = HAL_BLUETOOTH_CONNECTING;
}

void hal_bluetooth_disconnect(void)
{
    bluetooth.state = HAL_BLUETOOTH_READY;
}

void hal_bluetooth_set_stream(bool on)
{
    bluetooth.streaming = on;
}

void hal_bluetooth_service(void)
{
}

const HalBluetoothStatus *hal_bluetooth_status(void)
{
    return &bluetooth;
}
