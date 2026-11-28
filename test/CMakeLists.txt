add_executable(tinyjson_tests
    main.cpp
    test_reader.cpp
    test_writer.cpp
    test_memory.cpp
    test_fuzz.cpp
    test_conformance.cpp
    test_typed.cpp
    test_depth.cpp
)
# std::string targets are compiled in for the tests only (the core stays STL-free).
target_compile_definitions(tinyjson_tests PRIVATE TinyJSON_ENABLE_STD_STRING=1 TinyJSON_ENABLE_STD_VECTOR=1)
target_link_libraries(tinyjson_tests PRIVATE TinyJSON)
target_compile_options(tinyjson_tests PRIVATE -Wall -Wextra -Wpedantic)

if(TINYJSON_SANITIZE)
    target_compile_options(tinyjson_tests PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(tinyjson_tests PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME tinyjson_unit_tests COMMAND tinyjson_tests)

# Manual, long-running fuzzer. Not registered with CTest.
add_executable(tinyjson_fuzz fuzz_long.cpp)
target_link_libraries(tinyjson_fuzz PRIVATE TinyJSON)
if(TINYJSON_SANITIZE)
    target_compile_options(tinyjson_fuzz PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(tinyjson_fuzz PRIVATE -fsanitize=address,undefined)
endif()

# The same harness with a different path separator ('/' instead of '.').
add_executable(tinyjson_tests_separator main.cpp test_separator.cpp)
target_link_libraries(tinyjson_tests_separator PRIVATE TinyJSON)
target_compile_definitions(tinyjson_tests_separator PRIVATE TinyJSON_PATH_SEPARATOR='/')
target_compile_options(tinyjson_tests_separator PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME tinyjson_separator_tests COMMAND tinyjson_tests_separator)

