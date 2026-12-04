add_library(fosios_window STATIC
    window_entry.c
    window_fonts.c
)
target_include_directories(fosios_window PUBLIC include)
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(fosios_window
        PUBLIC FOSIOS_WINDOW_SECTIONS
        PRIVATE ECHO_NP_FACES_SECTIONS ECHO_RESIDENT_TABLES
    )
endif()
target_link_libraries(fosios_window
    PUBLIC echo_core echo_gfx
    PRIVATE echo_options echo_compact echo_lto
)

add_library(fosios_app STATIC
    app.c
    awake.c
    bt_probe_text.c
    catalog.c
    chrome.c
    cover.c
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
    spoken_lists.c
    station_editor.c
    station_player.c
    tracklist.c
    tuner.c
    window.c
)
target_include_directories(fosios_app PUBLIC include)
if(FOSIOS_BLUETOOTH_PROBE)
    target_sources(fosios_app PRIVATE bt_probe.c)
else()
    target_sources(fosios_app PRIVATE bt_probe_off.c)
endif()
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(fosios_app PRIVATE ECHO_RESIDENT_TABLES ECHO_STARTUP_SECTIONS)
endif()
target_link_libraries(fosios_app
    PUBLIC fosios_window fosios_radio echo_engine echo_fonts echo_ui echo_gfx echo_hal
    PRIVATE echo_options echo_compact echo_lto
)
