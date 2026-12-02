add_executable(test_palette test_palette.c)
target_link_libraries(test_palette PRIVATE fosios_app echo_options)
add_test(NAME test_palette COMMAND test_palette)
