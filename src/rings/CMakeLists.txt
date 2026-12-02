add_library(fosios_rings STATIC
    ring.c
)
target_include_directories(fosios_rings PUBLIC include)
target_link_libraries(fosios_rings
    PUBLIC echo_core echo_hal
    PRIVATE echo_options echo_compact
)
