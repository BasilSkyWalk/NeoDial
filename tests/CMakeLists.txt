add_library(neodial_hal_stubs STATIC hal_stubs.c)
target_link_libraries(neodial_hal_stubs PUBLIC echo_hal PRIVATE echo_options)

foreach(neodial_test palette draw input dac_keys motion awake bt_menu window home lists tuner setup dial)
    add_executable(test_${neodial_test} test_${neodial_test}.c)
    target_link_libraries(test_${neodial_test} PRIVATE neodial_app neodial_hal_stubs echo_options)
    add_test(NAME test_${neodial_test} COMMAND test_${neodial_test})
endforeach()

add_executable(test_library test_library.c)
target_link_libraries(test_library PRIVATE neodial_app neodial_hal_stubs echo_library_scan echo_options)
add_test(NAME test_library COMMAND test_library)

add_executable(test_radio test_radio.c)
target_link_libraries(test_radio PRIVATE neodial_radio echo_options)
add_test(NAME test_radio COMMAND test_radio)

add_executable(test_stations test_stations.c memory_files.c)
target_link_libraries(test_stations PRIVATE neodial_radio echo_library_scan echo_options)
add_test(NAME test_stations COMMAND test_stations)
