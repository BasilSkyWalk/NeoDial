add_library(fosios_radio STATIC
    band.c
    schedule.c
    station_file.c
    stations.c
)
target_include_directories(fosios_radio PUBLIC include)
target_link_libraries(fosios_radio
    PUBLIC echo_core echo_library echo_hal
    PRIVATE echo_options echo_compact
)
