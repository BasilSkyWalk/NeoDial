cmake_minimum_required(VERSION 3.25)

project(fosios LANGUAGES C)

set(ECHO_ENGINE_ONLY ON CACHE BOOL "FosiOS supplies its own interface" FORCE)
set(ECHO_INTERFACE fosios_app CACHE STRING "The interface the engine's platforms link" FORCE)
set(ECHO_FACES_LIBRARY fosios_window CACHE STRING "What the firmware loads into the faces window" FORCE)
option(FOSIOS_BUILD_TESTS "Build the FosiOS host tests" ON)
option(FOSIOS_BLUETOOTH_PROBE "Settings > Bluetooth opens a test screen that powers the module and shows its replies" OFF)

add_subdirectory(engine)
add_subdirectory(src/radio)
add_subdirectory(src/fosios)

if(FOSIOS_BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    add_subdirectory(tests)
endif()
