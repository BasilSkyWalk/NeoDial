#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "library/library.h"
#include "neodial/row_list.h"
#include "radio/station_file.h"
#include "radio/stations.h"

typedef enum EditorPage {
    EDITOR_LIST,
    EDITOR_ACTIONS,
    EDITOR_KINDS,
    EDITOR_PICK
} EditorPage;

typedef enum EditorStep {
    EDITOR_STAY,
    EDITOR_BACK,
    EDITOR_PUSH,
    EDITOR_TO_LIST
} EditorStep;

typedef struct EditorOutcome {
    EditorStep step;
    EditorPage page;
    bool band_changed;
    const char *toast;
} EditorOutcome;

typedef struct StationEditor {
    Stations *stations;
    const Library *library;
    StationTotals *totals;
    StationFileProgress progress;
    bool counted;
    int chosen;
    int moving;
    StationRule kind;
    uint16_t decades[STATIONS_DECADES_MOST];
    int decade_count;
    RowList list;
    RowList menu;
    RowList pick;
} StationEditor;

void station_editor_init(StationEditor *editor, Stations *stations, const Library *library,
                         StationTotals *totals, StationFileProgress progress);
void station_editor_open(StationEditor *editor);
RowList *station_editor_rows(StationEditor *editor, EditorPage page);
void station_editor_prepare(StationEditor *editor, EditorPage page);
bool station_editor_turn(StationEditor *editor, EditorPage page, int direction);
EditorOutcome station_editor_ok(StationEditor *editor, EditorPage page);
bool station_editor_drop(StationEditor *editor);
void station_editor_label(const StationEditor *editor, EditorPage page, char *buffer,
                          uint32_t capacity);
const char *station_editor_hint(const StationEditor *editor, EditorPage page);
uint32_t station_editor_artist_seconds(const Library *library, uint16_t artist);
