#include "memory_files.h"

#include <stdlib.h>
#include <string.h>

typedef struct MemoryFile {
    char path[64];
    uint8_t *bytes;
    uint32_t size;
} MemoryFile;

static MemoryFile files[MEMORY_FILES_MOST];
static int open_files;

static MemoryFile *find(const char *path)
{
    for (int index = 0; index < MEMORY_FILES_MOST; index++) {
        if (files[index].bytes != NULL && strcmp(files[index].path, path) == 0) {
            return &files[index];
        }
    }
    return NULL;
}

void memory_files_reset(void)
{
    for (int index = 0; index < MEMORY_FILES_MOST; index++) {
        free(files[index].bytes);
        files[index] = (MemoryFile){0};
    }
    open_files = 0;
}

int memory_files_open_count(void)
{
    return open_files;
}

bool memory_files_patch(const char *path, uint32_t offset, uint8_t value)
{
    MemoryFile *file = find(path);
    if (file == NULL || offset >= file->size) {
        return false;
    }
    file->bytes[offset] = value;
    return true;
}

HalReserveResult hal_file_reserve(const char *path, uint32_t size)
{
    if (find(path) != NULL) {
        return HAL_RESERVE_EXISTS;
    }
    for (int index = 0; index < MEMORY_FILES_MOST; index++) {
        if (files[index].bytes == NULL) {
            files[index].bytes = calloc(1, size == 0 ? 1 : size);
            files[index].size = size;
            strncpy(files[index].path, path, sizeof files[index].path - 1);
            return HAL_RESERVE_CREATED;
        }
    }
    return HAL_RESERVE_NO_SPACE;
}

HalReserveResult hal_file_grow(const char *path, uint32_t size)
{
    MemoryFile *file = find(path);
    if (file == NULL) {
        return HAL_RESERVE_FAILED;
    }
    if (size > file->size) {
        uint8_t *grown = realloc(file->bytes, size);
        if (grown == NULL) {
            return HAL_RESERVE_NO_SPACE;
        }
        memset(grown + file->size, 0, size - file->size);
        file->bytes = grown;
        file->size = size;
    }
    return HAL_RESERVE_EXISTS;
}

bool hal_file_write_at(const char *path, uint32_t offset, const void *bytes, uint32_t length)
{
    MemoryFile *file = find(path);
    if (file == NULL || offset > file->size || length > file->size - offset) {
        return false;
    }
    memcpy(file->bytes + offset, bytes, length);
    return true;
}

bool hal_file_open(HalFile *file, const char *path)
{
    MemoryFile *found = find(path);
    if (found == NULL) {
        return false;
    }
    *file = (HalFile){.handle = (int32_t)(found - files), .size = found->size};
    open_files++;
    return true;
}

bool hal_file_read(HalFile file, uint32_t offset, void *buffer, uint32_t length)
{
    if (file.handle < 0 || file.handle >= MEMORY_FILES_MOST) {
        return false;
    }
    MemoryFile *found = &files[file.handle];
    if (found->bytes == NULL || offset > found->size || length > found->size - offset) {
        return false;
    }
    memcpy(buffer, found->bytes + offset, length);
    return true;
}

void hal_file_close(HalFile *file)
{
    file->handle = -1;
    open_files--;
}
