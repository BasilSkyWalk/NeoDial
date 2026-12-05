#include <stddef.h>

#include "device/fat.h"
#include "fat_layout.h"

#define FAT32_ENTRY_MASK 0x0FFFFFFFu
#define INFO_LEAD_SIGNATURE 0x41615252u
#define INFO_STRUCT_SIGNATURE 0x61417272u
#define INFO_UNKNOWN 0xFFFFFFFFu

enum {
    ENTRY_SIZE = 32,
    ENTRY_DELETED = 0xE5,
    ATTRIBUTES = 11,
    ATTRIBUTE_LONG_NAME = 0x0F,
    LONG_NAME_CHECKSUM = 13,
    LONG_NAME_MAX_ENTRIES = 20,
    SHORT_NAME_LENGTH = 11,
    FIRST_CLUSTER = 2,
    MOST_ENTRIES_PER_SECTOR = FAT_SECTOR_SIZE / 2,
    INFO_STRUCT_OFFSET = 484,
    INFO_FREE_OFFSET = 488,
    INFO_NEXT_OFFSET = 492
};

static const uint8_t DELETED_MARK = ENTRY_DELETED;

static size_t component_length(const char *path)
{
    size_t length = 0;
    while (path[length] != '\0' && path[length] != '/') {
        length++;
    }
    return length;
}

static bool find_file(FatVolume *volume, const char *path, FatFile *directory, FatFile *found)
{
    *directory = fat_root_directory(volume);
    while (*path == '/') {
        path++;
    }
    while (*path != '\0') {
        size_t length = component_length(path);
        const char *rest = path + length;
        while (*rest == '/') {
            rest++;
        }
        if (!fat_find_entry(volume, directory, path, length, found)) {
            return false;
        }
        if (*rest == '\0') {
            return !found->directory;
        }
        if (!found->directory) {
            return false;
        }
        found->cursor_index = 0;
        found->cursor_cluster = 0;
        *directory = *found;
        path = rest;
    }
    return false;
}

static const uint8_t *entry_at(FatVolume *volume, FatFile directory, uint32_t index)
{
    directory.cursor_index = 0;
    directory.cursor_cluster = 0;
    return fat_read_entry(volume, &directory, index);
}

static uint8_t short_name_checksum(const uint8_t *entry)
{
    uint8_t sum = 0;
    for (int index = 0; index < SHORT_NAME_LENGTH; index++) {
        sum = (uint8_t)(((sum & 1u) << 7) + (sum >> 1) + entry[index]);
    }
    return sum;
}

static bool mark_deleted(FatVolume *volume, FatFile directory, uint32_t index)
{
    uint32_t offset = index * ENTRY_SIZE;
    uint32_t lba = 0;
    directory.cursor_index = 0;
    directory.cursor_cluster = 0;
    return fat_file_sector(volume, &directory, offset / FAT_SECTOR_SIZE, &lba) &&
           fat_update_bytes(volume, lba, offset % FAT_SECTOR_SIZE, &DELETED_MARK, 1);
}

static bool mark_entries_deleted(FatVolume *volume, FatFile directory, uint32_t index)
{
    const uint8_t *entry = entry_at(volume, directory, index);
    if (entry == NULL) {
        return false;
    }
    uint8_t checksum = short_name_checksum(entry);
    if (!mark_deleted(volume, directory, index)) {
        return false;
    }
    for (uint32_t back = 1; back <= LONG_NAME_MAX_ENTRIES && back <= index; back++) {
        entry = entry_at(volume, directory, index - back);
        if (entry == NULL || entry[0] == ENTRY_DELETED ||
            entry[ATTRIBUTES] != ATTRIBUTE_LONG_NAME || entry[LONG_NAME_CHECKSUM] != checksum) {
            return true;
        }
        if (!mark_deleted(volume, directory, index - back)) {
            return false;
        }
    }
    return true;
}

static uint32_t entries_per_sector(const FatVolume *volume)
{
    return volume->type == FAT_TYPE_16 ? FAT_SECTOR_SIZE / 2 : FAT_SECTOR_SIZE / 4;
}

static uint32_t read_link(const FatVolume *volume, const uint8_t *sector, uint32_t within)
{
    if (volume->type == FAT_TYPE_16) {
        return fat_le16(sector + within * 2);
    }
    return fat_le32(sector + within * 4) & FAT32_ENTRY_MASK;
}

static void clear_link(const FatVolume *volume, uint8_t *sector, uint32_t within)
{
    if (volume->type == FAT_TYPE_16) {
        sector[within * 2] = 0;
        sector[within * 2 + 1] = 0;
        return;
    }
    uint8_t *bytes = sector + within * 4;
    bytes[0] = 0;
    bytes[1] = 0;
    bytes[2] = 0;
    bytes[3] = (uint8_t)(bytes[3] & 0xF0u);
}

static bool is_link(const FatVolume *volume, uint32_t cluster)
{
    return cluster >= FIRST_CLUSTER && cluster < volume->cluster_count + FIRST_CLUSTER;
}

static bool clear_copies(FatVolume *volume, uint32_t sector_index, const uint8_t *cleared)
{
    uint32_t per_sector = entries_per_sector(volume);
    for (uint32_t copy = 1; copy < volume->fat_count; copy++) {
        uint32_t lba = volume->fat_start + copy * volume->fat_sectors + sector_index;
        uint8_t *sector = fat_sector_for_update(volume, lba);
        if (sector == NULL) {
            return false;
        }
        for (uint32_t within = 0; within < per_sector; within++) {
            if ((cleared[within / 8] >> (within % 8)) & 1u) {
                clear_link(volume, sector, within);
            }
        }
        if (!fat_commit_sector(volume, lba)) {
            return false;
        }
    }
    return true;
}

static bool free_chain(FatVolume *volume, uint32_t first, uint32_t *freed)
{
    uint32_t per_sector = entries_per_sector(volume);
    uint32_t cluster = first;
    uint32_t left = volume->cluster_count;
    *freed = 0;
    while (is_link(volume, cluster)) {
        uint32_t sector_index = cluster / per_sector;
        uint32_t lba = volume->fat_start + sector_index;
        uint8_t cleared[MOST_ENTRIES_PER_SECTOR / 8] = {0};
        uint8_t *sector = fat_sector_for_update(volume, lba);
        if (sector == NULL) {
            return false;
        }
        while (is_link(volume, cluster) && cluster / per_sector == sector_index) {
            if (left == 0) {
                return false;
            }
            left--;
            uint32_t within = cluster % per_sector;
            cluster = read_link(volume, sector, within);
            clear_link(volume, sector, within);
            cleared[within / 8] = (uint8_t)(cleared[within / 8] | (1u << (within % 8)));
            (*freed)++;
        }
        if (!fat_commit_sector(volume, lba) || !clear_copies(volume, sector_index, cleared)) {
            return false;
        }
    }
    volume->fat_sector_valid = false;
    return true;
}

static void put32(uint8_t *bytes, uint32_t value)
{
    for (int index = 0; index < 4; index++) {
        bytes[index] = (uint8_t)(value >> (8 * index));
    }
}

static bool note_free_space(FatVolume *volume, uint32_t first, uint32_t freed)
{
    volume->free_hint = first;
    if (volume->info_sector == 0) {
        return true;
    }
    uint8_t *sector = fat_sector_for_update(volume, volume->info_sector);
    if (sector == NULL) {
        return false;
    }
    if (fat_le32(sector) != INFO_LEAD_SIGNATURE ||
        fat_le32(sector + INFO_STRUCT_OFFSET) != INFO_STRUCT_SIGNATURE) {
        return true;
    }
    uint32_t free_count = fat_le32(sector + INFO_FREE_OFFSET);
    if (free_count != INFO_UNKNOWN) {
        put32(sector + INFO_FREE_OFFSET, free_count + freed);
    }
    put32(sector + INFO_NEXT_OFFSET, first);
    return fat_commit_sector(volume, volume->info_sector);
}

bool fat_delete(FatVolume *volume, const char *path)
{
    volume->parent_valid = false;
    if (volume->device.write == NULL || volume->type == FAT_TYPE_EXFAT) {
        return false;
    }
    FatFile directory;
    FatFile found;
    if (!find_file(volume, path, &directory, &found)) {
        return false;
    }
    uint32_t index = volume->found_entry;
    if (!mark_entries_deleted(volume, directory, index)) {
        return false;
    }
    uint32_t freed = 0;
    if (!is_link(volume, found.first_cluster)) {
        return true;
    }
    return free_chain(volume, found.first_cluster, &freed) &&
           note_free_space(volume, found.first_cluster, freed);
}
