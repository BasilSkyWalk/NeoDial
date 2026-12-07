cmake_minimum_required(VERSION 3.25)

project(neodial LANGUAGES C)

set(ECHO_ENGINE_ONLY ON CACHE BOOL "NeoDial supplies its own interface" FORCE)
set(ECHO_INTERFACE neodial_app CACHE STRING "The interface the engine's platforms link" FORCE)
set(ECHO_FACES_LIBRARY neodial_window CACHE STRING "What the firmware loads into the faces window" FORCE)
set(ECHO_PRODUCT_NAME "NeoDial" CACHE STRING "The player's name to a computer over USB" FORCE)
set(ECHO_FIRMWARE_VERSION "1.2.0" CACHE STRING "NeoDial's version, shown in Settings, About")
set(ECHO_NEO_IMAGE_NUMBER "303" CACHE STRING "DP3_V<number>.IMG, one higher for each release")
option(NEODIAL_BUILD_TESTS "Build the NeoDial host tests" ON)

add_subdirectory(engine)
add_subdirectory(src/radio)
add_subdirectory(src/neodial)

if(NEODIAL_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_subdirectory(tests)
endif()
