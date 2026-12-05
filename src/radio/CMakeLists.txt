add_library(neodial_radio STATIC
    band.c
    schedule.c
    station_file.c
    stations.c
)
target_include_directories(neodial_radio PUBLIC include)
target_link_libraries(neodial_radio
    PUBLIC echo_core echo_library echo_hal
    PRIVATE echo_options echo_compact
)
