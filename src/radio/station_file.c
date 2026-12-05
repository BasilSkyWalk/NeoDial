#include "radio/station_file.h"

#include "core/hash.h"
#include "library/library_browse.h"

enum {
    MAGIC = 0x49444152,
    LINEUP_MAGIC = 0x4E494C52,
    BATCH = 8,
    PROGRESS_EVERY = 64,
    MEMBERS_START = STATION_FILE_HEADER_BYTES + STATIONS_MOST * STATION_FILE_RECORD_BYTES,
    LINEUP_HEADER_BYTES = 12,
    LINEUP_ENTRY_BYTES = 40,
    LINEUP_CHECKED_BYTES = STATION_LINEUP_BYTES - 4
};

const char STATION_FILE_PATH[] = "/.echo/radio.bin";
const char STATION_LINEUP_PATH[] = "/.echo/radio_lineup.bin";

typedef struct Writer {
    uint32_t tracks;
    const StationFactsSource *facts;
    const Station *stations;
    int count;
    uint32_t regions[STATIONS_MOST];
    uint32_t counts[STATIONS_MOST];
    uint32_t seconds[STATIONS_MOST];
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

static uint32_t members_offset(uint32_t tracks, uint32_t region, uint32_t member)
{
    return MEMBERS_START + 2 * (region * tracks + member);
}

static bool make_room(const char *path, uint32_t size)
{
    HalReserveResult reserved = hal_file_reserve(path, size);
    if (reserved == HAL_RESERVE_EXISTS) {
        reserved = hal_file_grow(path, size);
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
           hal_file_write_at(STATION_FILE_PATH,
                             members_offset(writer->tracks, writer->regions[station], first), bytes,
                             2 * filled);
}

static bool add_member(Writer *writer, int station, uint16_t track, uint32_t duration_ms)
{
    if (writer->counts[station] >= writer->tracks) {
        return true;
    }
    writer->batch[station][writer->filled[station]++] = track;
    writer->counts[station]++;
    writer->seconds[station] += duration_ms / 1000;
    return writer->filled[station] < BATCH || flush(writer, station);
}

static bool needs_facts(const Writer *writer)
{
    for (int station = 0; station < writer->count; station++) {
        if (station_needs_facts(writer->stations[station].rule)) {
            return writer->facts != NULL && writer->facts->facts != NULL;
        }
    }
    return false;
}

static bool write_rule_members(Writer *writer, const Library *library, StationFileProgress progress)
{
    StationYears years = {.album = LIBRARY_NONE};
    bool extra = needs_facts(writer);
    uint32_t music = library_music_count(library, LIBRARY_TRACKS);
    for (uint32_t index = 0; index < music; index++) {
        LibraryTrack track;
        if (library_read_track(library, index, &track)) {
            StationFacts facts = {.year = stations_album_year(library, track.album, &years),
                                  .played = true};
            if (extra) {
                writer->facts->facts(writer->facts->context, (uint16_t)index, &track, &facts);
            }
            for (int station = 0; station < writer->count; station++) {
                if (station_includes(&writer->stations[station], &track, &facts) &&
                    !add_member(writer, station, (uint16_t)index, track.duration_ms)) {
                    return false;
                }
            }
        }
        if (progress != NULL && (index + 1) % PROGRESS_EVERY == 0) {
            progress(index + 1, music);
        }
    }
    return true;
}

static bool write_playlist_members(Writer *writer, const Library *library)
{
    for (int station = 0; station < writer->count; station++) {
        const Station *playlist = &writer->stations[station];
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
            LibraryTrack track;
            if (browse_item(library, query, position, &item) &&
                library_read_track(library, item.index, &track) &&
                !add_member(writer, station, item.index, track.duration_ms)) {
                return false;
            }
        }
    }
    return true;
}

static bool write_members(Writer *writer, const Library *library, StationFileProgress progress)
{
    if (!write_rule_members(writer, library, progress) ||
        !write_playlist_members(writer, library)) {
        return false;
    }
    for (int station = 0; station < writer->count; station++) {
        if (!flush(writer, station)) {
            return false;
        }
    }
    return true;
}

static bool write_records(const Stations *stations)
{
    for (int index = 0; index < stations->count; index++) {
        const Station *station = &stations->list[index];
        uint8_t record[STATION_FILE_RECORD_BYTES] = {0};
        put_le32(record, station->id);
        record[4] = (uint8_t)station->rule;
        record[5] = station->hidden;
        record[6] = station->mine;
        record[7] = station->added;
        put_le16(record + 8, station->subject);
        put_le32(record + 12, station->seconds);
        put_le32(record + 16, station->first);
        put_le32(record + 20, station->members);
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

void station_lineup_encode(const Stations *stations, uint8_t *bytes)
{
    for (int index = 0; index < STATION_LINEUP_BYTES; index++) {
        bytes[index] = 0;
    }
    put_le32(bytes, LINEUP_MAGIC);
    put_le32(bytes + 4, STATION_LINEUP_VERSION);
    put_le32(bytes + 8, (uint32_t)stations->count);
    for (int index = 0; index < stations->count; index++) {
        const Station *station = &stations->list[index];
        uint8_t *entry = bytes + LINEUP_HEADER_BYTES + index * LINEUP_ENTRY_BYTES;
        entry[0] = (uint8_t)station->rule;
        entry[1] = station->hidden;
        entry[2] = station->mine;
        entry[3] = station->added;
        put_le16(entry + 4, station->subject);
        for (int at = 0; at < STATIONS_NAME_BYTES - 1 && station->name[at] != '\0'; at++) {
            entry[8 + at] = (uint8_t)station->name[at];
        }
    }
    put_le32(bytes + LINEUP_CHECKED_BYTES, hash_update(HASH_START, bytes, LINEUP_CHECKED_BYTES));
}

bool station_lineup_decode(const uint8_t *bytes, Stations *stations)
{
    *stations = (Stations){.count = 0};
    uint32_t count = le32(bytes + 8);
    if (le32(bytes) != LINEUP_MAGIC || le32(bytes + 4) != STATION_LINEUP_VERSION ||
        count > STATIONS_MOST ||
        le32(bytes + LINEUP_CHECKED_BYTES) !=
            hash_update(HASH_START, bytes, LINEUP_CHECKED_BYTES)) {
        return false;
    }
    for (uint32_t index = 0; index < count; index++) {
        const uint8_t *entry = bytes + LINEUP_HEADER_BYTES + index * LINEUP_ENTRY_BYTES;
        if (entry[0] >= STATION_RULE_COUNT) {
            *stations = (Stations){.count = 0};
            return false;
        }
        Station *station = &stations->list[index];
        *station = (Station){.rule = (StationRule)entry[0],
                             .hidden = entry[1] != 0,
                             .mine = entry[2] != 0,
                             .added = entry[3] != 0,
                             .subject = (uint16_t)le16(entry + 4)};
        for (int at = 0; at < STATIONS_NAME_BYTES; at++) {
            station->name[at] = (char)entry[8 + at];
        }
        station->name[STATIONS_NAME_BYTES - 1] = '\0';
    }
    stations->count = (int)count;
    return true;
}

static uint8_t lineup_bytes[STATION_LINEUP_BYTES];

static bool lineup_save(const Stations *stations)
{
    station_lineup_encode(stations, lineup_bytes);
    return make_room(STATION_LINEUP_PATH, STATION_LINEUP_BYTES) &&
           hal_file_write_at(STATION_LINEUP_PATH, 0, lineup_bytes, sizeof lineup_bytes);
}

static bool lineup_load(Stations *stations)
{
    HalFile file;
    *stations = (Stations){.count = 0};
    if (!hal_file_open(&file, STATION_LINEUP_PATH)) {
        return false;
    }
    bool read = hal_file_read(file, 0, lineup_bytes, sizeof lineup_bytes);
    hal_file_close(&file);
    return read && station_lineup_decode(lineup_bytes, stations);
}

bool station_file_build(const Library *library, Stations *stations, StationTotals *totals,
                        const StationFactsSource *facts, StationFileProgress progress)
{
    static Stations saved;
    StationExtras extras = facts != NULL ? facts->extras : (StationExtras){0};
    stations_defaults(stations, library, totals, extras);
    if (lineup_load(&saved)) {
        stations_merge(&saved, stations, library);
        *stations = saved;
    }
    Writer writer = {
        .tracks = library_count(library, LIBRARY_TRACKS),
        .facts = facts,
        .stations = stations->list,
        .count = stations->count,
    };
    for (int station = 0; station < stations->count; station++) {
        writer.regions[station] = (uint32_t)station;
    }
    if (!make_room(STATION_FILE_PATH,
                   members_offset(writer.tracks, (uint32_t)stations->count, 0)) ||
        !write_header(library, 0, 0) || !write_members(&writer, library, progress)) {
        return false;
    }
    int kept = 0;
    for (int station = 0; station < writer.count; station++) {
        Station built = stations->list[station];
        built.first = (uint32_t)station * writer.tracks;
        built.members = writer.counts[station];
        built.seconds = writer.seconds[station];
        if (built.members > 0 && (built.added || built.seconds >= STATIONS_MIN_SECONDS)) {
            stations->list[kept++] = built;
        }
    }
    stations->count = kept;
    return write_records(stations) && write_header(library, MAGIC, (uint32_t)stations->count) &&
           lineup_save(stations);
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
                             .added = record[7] != 0,
                             .subject = (uint16_t)le16(record + 8),
                             .seconds = le32(record + 12),
                             .first = le32(record + 16),
                             .members = le32(record + 20)};
        for (int at = 0; at < STATIONS_NAME_BYTES; at++) {
            station->name[at] = (char)record[24 + at];
        }
        station->name[STATIONS_NAME_BYTES - 1] = '\0';
    }
    hal_file_close(&file);
    stations->count = read ? (int)count : 0;
    return read;
}

bool station_file_save(const Library *library, const Stations *stations)
{
    HalFile file;
    uint32_t count = 0;
    if (!open_checked(&file, library, &count)) {
        return false;
    }
    hal_file_close(&file);
    return write_header(library, 0, 0) && write_records(stations) &&
           write_header(library, MAGIC, (uint32_t)stations->count) && lineup_save(stations);
}

static bool region_free(const Stations *stations, uint32_t tracks, uint32_t region)
{
    for (int index = 0; index < stations->count; index++) {
        if (stations->list[index].first == region * tracks) {
            return false;
        }
    }
    return true;
}

bool station_file_add(const Library *library, Stations *stations, Station station,
                      StationFileProgress progress)
{
    HalFile file;
    uint32_t count = 0;
    uint32_t tracks = library_count(library, LIBRARY_TRACKS);
    if (stations->count >= STATIONS_MOST || tracks == 0 || !open_checked(&file, library, &count)) {
        return false;
    }
    hal_file_close(&file);
    uint32_t region = 0;
    while (region < STATIONS_MOST && !region_free(stations, tracks, region)) {
        region++;
    }
    Writer writer = {.tracks = tracks, .stations = &station, .count = 1, .regions = {region}};
    if (region >= STATIONS_MOST ||
        !make_room(STATION_FILE_PATH, members_offset(tracks, region + 1, 0)) ||
        !write_members(&writer, library, progress) || writer.counts[0] == 0) {
        return false;
    }
    station.first = region * tracks;
    station.members = writer.counts[0];
    station.seconds = writer.seconds[0];
    stations->list[stations->count++] = station;
    if (!station_file_save(library, stations)) {
        stations->count--;
        return false;
    }
    return true;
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
