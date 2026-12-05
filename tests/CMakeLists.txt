add_library(fosios_hal_stubs STATIC hal_stubs.c)
target_link_libraries(fosios_hal_stubs PUBLIC echo_hal PRIVATE echo_options)

foreach(fosios_test palette draw input motion awake bt_menu window home lists tuner setup dial)
    add_executable(test_${fosios_test} test_${fosios_test}.c)
    target_link_libraries(test_${fosios_test} PRIVATE fosios_app fosios_hal_stubs echo_options)
    add_test(NAME test_${fosios_test} COMMAND test_${fosios_test})
endforeach()

add_executable(test_library test_library.c)
target_link_libraries(test_library PRIVATE fosios_app fosios_hal_stubs echo_library_scan echo_options)
add_test(NAME test_library COMMAND test_library)

add_executable(test_radio test_radio.c)
target_link_libraries(test_radio PRIVATE fosios_radio echo_options)
add_test(NAME test_radio COMMAND test_radio)

add_executable(test_stations test_stations.c memory_files.c)
target_link_libraries(test_stations PRIVATE fosios_radio echo_library_scan echo_options)
add_test(NAME test_stations COMMAND test_stations)
