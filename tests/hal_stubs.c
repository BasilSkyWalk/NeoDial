#include "hal/storage.h"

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
