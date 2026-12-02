#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "hal/storage.h"

enum {
    MEMORY_FILES_MOST = 4
};

void memory_files_reset(void);
int memory_files_open_count(void);
bool memory_files_patch(const char *path, uint32_t offset, uint8_t value);
