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
