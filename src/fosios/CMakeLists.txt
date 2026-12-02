add_library(fosios_app STATIC
    app.c
    chrome.c
    draw.c
    fonts.c
    home.c
    home_view.c
    input.c
    motion.c
    palette.c
)
target_include_directories(fosios_app PUBLIC include)
if(CMAKE_CROSSCOMPILING)
    target_compile_definitions(fosios_app PRIVATE ECHO_RESIDENT_TABLES ECHO_STARTUP_SECTIONS)
endif()
target_link_libraries(fosios_app
    PUBLIC echo_engine echo_fonts echo_ui echo_gfx echo_hal
    PRIVATE echo_options echo_compact echo_lto
)
