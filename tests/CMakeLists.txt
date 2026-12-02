add_library(fosios_hal_stubs STATIC hal_stubs.c)
target_link_libraries(fosios_hal_stubs PUBLIC echo_hal PRIVATE echo_options)

foreach(fosios_test palette input motion home lists)
    add_executable(test_${fosios_test} test_${fosios_test}.c)
    target_link_libraries(test_${fosios_test} PRIVATE fosios_app fosios_hal_stubs echo_options)
    add_test(NAME test_${fosios_test} COMMAND test_${fosios_test})
endforeach()
