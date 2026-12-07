add_library(neodial_window STATIC
    window_entry.c
    window_fonts.c
)
target_include_directories(neodial_window PUBLIC include)
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(neodial_window
        PUBLIC NEODIAL_WINDOW_SECTIONS
        PRIVATE ECHO_NP_FACES_SECTIONS ECHO_RESIDENT_TABLES
    )
endif()
target_link_libraries(neodial_window
    PUBLIC echo_core echo_gfx
    PRIVATE echo_options echo_compact echo_lto
)

add_library(neodial_app STATIC
    app.c
    awake.c
    bt_menu.c
    catalog.c
    dial.c
    chrome.c
    clock_setup.c
    cover.c
    dac_keys.c
    draw.c
    fonts.c
    history_facts.c
    home.c
    home_view.c
    input.c
    library_menu.c
    motion.c
    now_playing.c
    palette.c
    pointer_list.c
    prefs.c
    row_list.c
    setup.c
    shelf.c
    song_favorites.c
    spoken_lists.c
    station_editor.c
    station_player.c
    tracklist.c
    tuner.c
    window.c
)
target_include_directories(neodial_app PUBLIC include)
target_compile_definitions(neodial_app PUBLIC NEODIAL_VERSION="${ECHO_FIRMWARE_VERSION}")
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(neodial_app PRIVATE ECHO_RESIDENT_TABLES ECHO_STARTUP_SECTIONS)
endif()
target_link_libraries(neodial_app
    PUBLIC neodial_window neodial_radio echo_engine echo_fonts echo_ui echo_gfx echo_hal
    PRIVATE echo_options echo_compact echo_lto
)
