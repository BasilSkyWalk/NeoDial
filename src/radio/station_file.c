#include "radio/station_file.h"

#include "library/library_browse.h"

enum {
    MAGIC = 0x49444152,
    BATCH = 8,
    PROGRESS_EVERY = 64,
    MEMBERS_START = STATION_FILE_HEADER_BYTES + STATIONS_MOST * STATION_FILE_RECORD_BYTES
};

const char STATION_FILE_PATH[] = "/.echo/radio.bin";

typedef struct Writer {
    uint32_t tracks;
    uint32_t counts[STATIONS_MOST];
    uint16_t batch[STATIONS_MOST][BATCH];
    uint8_t filled[STATIONS_MOST];
} Writer;

static void put_le16(uint8_t *bytes, uint32_t value)
{
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8);
}

static void put_le32(uint8_t *bytes, uint32_t value)
{
    put_le16(bytes, value);
    put_le16(bytes + 2, value >> 16);
}

static uint32_t le16(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8;
}

static uint32_t le32(const uint8_t *bytes)
{
    return le16(bytes) | le16(bytes + 2) << 16;
}

static uint32_t members_offset(uint32_t tracks, int station, uint32_t member)
{
    return MEMBERS_START + 2 * ((uint32_t)station * tracks + member);
}

static bool make_room(uint32_t size)
{
    HalReserveResult reserved = hal_file_reserve(STATION_FILE_PATH, size);
    if (reserved == HAL_RESERVE_EXISTS) {
        reserved = hal_file_grow(STATION_FILE_PATH, size);
    }
    return reserved == HAL_RESERVE_EXISTS || reserved == HAL_RESERVE_CREATED;
}

static bool flush(Writer *writer, int station)
{
    uint32_t filled = writer->filled[station];
    uint32_t first = writer->counts[station] - filled;
    uint8_t bytes[2 * BATCH];
    for (uint32_t index = 0; index < filled; index++) {
        put_le16(bytes + 2 * index, writer->batch[station][index]);
    }
    writer->filled[station] = 0;
    return filled == 0 ||
           hal_file_write_at(STATION_FILE_PATH, members_offset(writer->tracks, station, first),
                             bytes, 2 * filled);
}

static bool add_member(Writer *writer, int station, uint16_t track)
{
    if (writer->counts[station] >= writer->tracks) {
        return true;
    }
    writer->batch[station][writer->filled[station]++] = track;
    writer->counts[station]++;
    return writer->filled[station] < BATCH || flush(writer, station);
}

static bool write_rule_members(Writer *writer, const Library *library, const Stations *stations,
                               StationFileProgress progress)
{
    StationYears years = {.album = LIBRARY_NONE};
    for (uint32_t index = 0; index < writer->tracks; index++) {
        LibraryTrack track;
        if (library_read_track(library, index, &track)) {
            uint16_t year = stations_album_year(library, track.album, &years);
            for (int station = 0; station < stations->count; station++) {
                if (station_includes(&stations->list[station], &track, year) &&
                    !add_member(writer, station, (uint16_t)index)) {
                    return false;
                }
            }
        }
        if (progress != NULL && (index + 1) % PROGRESS_EVERY == 0) {
            progress(index + 1, writer->tracks);
        }
    }
    return true;
}

static bool write_playlist_members(Writer *writer, const Library *library, const Stations *stations)
{
    for (int station = 0; station < stations->count; station++) {
        const Station *playlist = &stations->list[station];
        if (playlist->rule != STATION_PLAYLIST) {
            continue;
        }
        BrowseQuery query = {.kind = BROWSE_PLAYLIST_TRACKS,
                             .group = LIBRARY_PLAYLISTS,
                             .subject = playlist->subject,
                             .artist = LIBRARY_NONE};
        uint32_t count = browse_count(library, query);
        for (uint32_t position = 0; position < count; position++) {
            BrowseItem item;
            if (browse_item(library, query, position, &item) &&
                !add_member(writer, station, item.index)) {
                return false;
            }
        }
    }
    return true;
}

static bool write_records(const Writer *writer, const Stations *stations)
{
    for (int index = 0; index < stations->count; index++) {
        const Station *station = &stations->list[index];
        uint8_t record[STATION_FILE_RECORD_BYTES] = {0};
        put_le32(record, station->id);
        record[4] = (uint8_t)station->rule;
        record[5] = station->hidden;
        record[6] = station->mine;
        put_le16(record + 8, station->subject);
        put_le32(record + 12, station->seconds);
        put_le32(record + 16, (uint32_t)index * writer->tracks);
        put_le32(record + 20, writer->counts[index]);
        for (int at = 0; at < STATIONS_NAME_BYTES - 1 && station->name[at] != '\0'; at++) {
            record[24 + at] = (uint8_t)station->name[at];
        }
        if (!hal_file_write_at(STATION_FILE_PATH,
                               STATION_FILE_HEADER_BYTES + (uint32_t)index * sizeof record, record,
                               sizeof record)) {
            return false;
        }
    }
    return true;
}

static bool write_header(const Library *library, uint32_t magic, uint32_t count)
{
    uint8_t header[STATION_FILE_HEADER_BYTES];
    put_le32(header, magic);
    put_le32(header + 4, STATION_FILE_VERSION);
    put_le32(header + 8, library_fingerprint(library));
    put_le32(header + 12, count);
    return hal_file_write_at(STATION_FILE_PATH, 0, header, sizeof header);
}

bool station_file_build(const Library *library, Stations *stations, StationTotals *totals,
                        StationFileProgress progress)
{
    stations_defaults(stations, library, totals);
    Writer writer = {.tracks = library_count(library, LIBRARY_TRACKS)};
    if (!make_room(members_offset(writer.tracks, stations->count, 0)) ||
        !write_header(library, 0, 0) || !write_rule_members(&writer, library, stations, progress) ||
        !write_playlist_members(&writer, library, stations)) {
        return false;
    }
    for (int station = 0; station < stations->count; station++) {
        if (!flush(&writer, station)) {
            return false;
        }
    }
    return write_records(&writer, stations) &&
           write_header(library, MAGIC, (uint32_t)stations->count);
}

static bool open_checked(HalFile *file, const Library *library, uint32_t *count)
{
    uint8_t header[STATION_FILE_HEADER_BYTES];
    if (!hal_file_open(file, STATION_FILE_PATH)) {
        return false;
    }
    if (hal_file_read(*file, 0, header, sizeof header) && le32(header) == MAGIC &&
        le32(header + 4) == STATION_FILE_VERSION &&
        le32(header + 8) == library_fingerprint(library) && le32(header + 12) <= STATIONS_MOST) {
        *count = le32(header + 12);
        return true;
    }
    hal_file_close(file);
    return false;
}

static bool read_record(HalFile file, int index, uint8_t *record)
{
    return hal_file_read(file,
                         STATION_FILE_HEADER_BYTES + (uint32_t)index * STATION_FILE_RECORD_BYTES,
                         record, STATION_FILE_RECORD_BYTES);
}

bool station_file_load(const Library *library, Stations *stations)
{
    HalFile file;
    uint32_t count = 0;
    *stations = (Stations){.count = 0};
    if (!open_checked(&file, library, &count)) {
        return false;
    }
    bool read = true;
    for (uint32_t index = 0; index < count && read; index++) {
        uint8_t record[STATION_FILE_RECORD_BYTES];
        read = read_record(file, (int)index, record);
        Station *station = &stations->list[index];
        *station = (Station){.id = le32(record),
                             .rule = (StationRule)record[4],
                             .hidden = record[5] != 0,
                             .mine = record[6] != 0,
                             .subject = (uint16_t)le16(record + 8),
                             .seconds = le32(record + 12)};
        for (int at = 0; at < STATIONS_NAME_BYTES; at++) {
            station->name[at] = (char)record[24 + at];
        }
        station->name[STATIONS_NAME_BYTES - 1] = '\0';
    }
    hal_file_close(&file);
    stations->count = read ? (int)count : 0;
    return read;
}

bool station_members_open(StationMembers *members, const Library *library, int station)
{
    uint32_t count = 0;
    uint8_t record[STATION_FILE_RECORD_BYTES];
    *members = (StationMembers){.library = library};
    if (!open_checked(&members->file, library, &count)) {
        return false;
    }
    if (station < 0 || (uint32_t)station >= count || !read_record(members->file, station, record)) {
        hal_file_close(&members->file);
        return false;
    }
    members->first = le32(record + 16);
    members->count = le32(record + 20);
    members->open = true;
    return true;
}

void station_members_close(StationMembers *members)
{
    if (members->open) {
        hal_file_close(&members->file);
    }
    members->open = false;
}

bool station_members_track(const StationMembers *members, uint32_t member, uint16_t *track)
{
    uint8_t bytes[2];
    if (!members->open || member >= members->count ||
        !hal_file_read(members->file, MEMBERS_START + 2 * (members->first + member), bytes,
                       sizeof bytes)) {
        return false;
    }
    *track = (uint16_t)le16(bytes);
    return true;
}

static bool song_at(void *context, uint32_t member, ScheduleSong *song)
{
    const StationMembers *members = context;
    LibraryTrack track;
    uint16_t index = 0;
    if (!station_members_track(members, member, &index) ||
        !library_read_track(members->library, index, &track)) {
        return false;
    }
    *song =
        (ScheduleSong){.track = index, .artist = track.artist, .duration_ms = track.duration_ms};
    return true;
}

ScheduleSource station_members_source(StationMembers *members)
{
    return (ScheduleSource){.count = members->count, .song_at = song_at, .context = members};
}

bool station_file_set_hidden(const Library *library, int station, bool hidden)
{
    HalFile file;
    uint32_t count = 0;
    if (!open_checked(&file, library, &count)) {
        return false;
    }
    hal_file_close(&file);
    if (station < 0 || (uint32_t)station >= count) {
        return false;
    }
    uint8_t value = hidden;
    uint32_t offset = STATION_FILE_HEADER_BYTES + (uint32_t)station * STATION_FILE_RECORD_BYTES + 5;
    return hal_file_write_at(STATION_FILE_PATH, offset, &value, 1);
}
