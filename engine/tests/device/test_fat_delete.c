#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "check.h"
#include "device/fat.h"
#include "sparse_card.h"

enum {
    IMAGE_SIZE = 3 * 1024 * 1024,
    SMALL_SIZE = 4096,
    SECTOR_SIZE = 512
};

static const char IMAGE[] = "/DP3_V228.IMG";
static const char OLDER_IMAGE[] = "/DP3_V227.IMG";
static const char LONG_NAME[] = "/an image with a long name.img";

typedef struct Card {
    SparseCard sparse;
    FatVolume volume;
} Card;

static Card *mounted(const char *name)
{
    static Card card;
    CHECK(sparse_card_load(&card.sparse, name));
    CHECK(fat_mount(&card.volume, sparse_card_device(&card.sparse)));
    return &card;
}

static void remount(Card *card)
{
    CHECK(fat_mount(&card->volume, sparse_card_device(&card->sparse)));
}

static uint32_t first_cluster(Card *card, const char *path)
{
    FatFile file;
    CHECK(fat_open(&card->volume, path, &file));
    return file.first_cluster;
}

static bool exists(Card *card, const char *path)
{
    FatFile file;
    return fat_open(&card->volume, path, &file);
}

static bool listed(Card *card, const char *name)
{
    FatDirCursor cursor;
    FatDirEntry entry;
    CHECK(fat_open_directory(&card->volume, "/", &cursor));
    while (fat_next_entry(&card->volume, &cursor, &entry)) {
        if (strcmp(entry.name, name) == 0) {
            return true;
        }
    }
    return false;
}

static void check_fat_copies_match(Card *card)
{
    const FatVolume *volume = &card->volume;
    if (volume->fat_count < 2) {
        return;
    }
    const uint8_t *first = card->sparse.bytes + (size_t)volume->fat_start * SECTOR_SIZE;
    const uint8_t *second = first + (size_t)volume->fat_sectors * SECTOR_SIZE;
    CHECK_EQUAL(0, memcmp(first, second, (size_t)volume->fat_sectors * SECTOR_SIZE));
}

static void check_space_comes_back(const char *name)
{
    Card *card = mounted(name);
    CHECK_EQUAL(FAT_RESERVE_CREATED, fat_reserve(&card->volume, IMAGE, IMAGE_SIZE));
    uint32_t first = first_cluster(card, IMAGE);
    CHECK(fat_delete(&card->volume, IMAGE));
    CHECK(!exists(card, IMAGE));
    CHECK(!listed(card, "DP3_V228.IMG"));
    check_fat_copies_match(card);
    CHECK_EQUAL(FAT_RESERVE_CREATED, fat_reserve(&card->volume, OLDER_IMAGE, IMAGE_SIZE));
    CHECK_EQUAL(first, first_cluster(card, OLDER_IMAGE));
    remount(card);
    CHECK(fat_delete(&card->volume, OLDER_IMAGE));
    remount(card);
    CHECK(!exists(card, OLDER_IMAGE));
    CHECK_EQUAL(FAT_RESERVE_CREATED, fat_reserve(&card->volume, IMAGE, IMAGE_SIZE));
    CHECK_EQUAL(first, first_cluster(card, IMAGE));
    check_fat_copies_match(card);
    sparse_card_free(&card->sparse);
}

static void a_deleted_image_is_gone_and_its_space_is_reused_on_fat32(void)
{
    check_space_comes_back("fat32_mbr");
}

static void a_deleted_image_is_gone_and_its_space_is_reused_on_fat16(void)
{
    check_space_comes_back("fat16_superfloppy");
}

static void deleting_a_long_name_removes_all_its_entries(void)
{
    Card *card = mounted("fat32_mbr");
    CHECK_EQUAL(FAT_RESERVE_CREATED, fat_reserve(&card->volume, LONG_NAME, SMALL_SIZE));
    CHECK(listed(card, "an image with a long name.img"));
    CHECK(fat_delete(&card->volume, LONG_NAME));
    CHECK(!exists(card, LONG_NAME));
    CHECK(!listed(card, "an image with a long name.img"));
    remount(card);
    CHECK(!exists(card, LONG_NAME));
    sparse_card_free(&card->sparse);
}

static void other_files_survive_a_delete(void)
{
    Card *card = mounted("fat32_mbr");
    CHECK_EQUAL(FAT_RESERVE_CREATED, fat_reserve(&card->volume, OLDER_IMAGE, IMAGE_SIZE));
    CHECK_EQUAL(FAT_RESERVE_CREATED, fat_reserve(&card->volume, IMAGE, IMAGE_SIZE));
    uint32_t newer = first_cluster(card, IMAGE);
    CHECK(fat_delete(&card->volume, OLDER_IMAGE));
    remount(card);
    CHECK(exists(card, IMAGE));
    CHECK_EQUAL(newer, first_cluster(card, IMAGE));
    CHECK(exists(card, "/README.TXT"));
    CHECK(exists(card, "/notes.txt"));
    FatFile file;
    CHECK(fat_open(&card->volume, IMAGE, &file));
    CHECK_EQUAL(IMAGE_SIZE, file.size);
    sparse_card_free(&card->sparse);
}

static void folders_missing_files_and_exfat_are_left_alone(void)
{
    Card *card = mounted("fat32_mbr");
    CHECK(!fat_delete(&card->volume, "/missing.img"));
    CHECK(!fat_delete(&card->volume, "/Music"));
    CHECK(!fat_delete(&card->volume, "/"));
    CHECK_EQUAL(0, card->sparse.writes);
    FatDirCursor music;
    CHECK(fat_open_directory(&card->volume, "/Music", &music));
    sparse_card_free(&card->sparse);
    card = mounted("exfat_mbr");
    CHECK(!fat_delete(&card->volume, "/README.TXT"));
    CHECK_EQUAL(0, card->sparse.writes);
    sparse_card_free(&card->sparse);
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_deleted_image_is_gone_and_its_space_is_reused_on_fat32),
        TEST_CASE(a_deleted_image_is_gone_and_its_space_is_reused_on_fat16),
        TEST_CASE(deleting_a_long_name_removes_all_its_entries),
        TEST_CASE(other_files_survive_a_delete),
        TEST_CASE(folders_missing_files_and_exfat_are_left_alone),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
