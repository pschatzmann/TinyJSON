# The Arduino examples build on the desktop against the Arduino-Emulator library.
# Locate it with -DARDUINO_EMULATOR_DIR=<path>, or set the ARDUINO_EMULATOR_DIR
# environment variable. Without it the examples are skipped and the rest still builds.
set(ARDUINO_EMULATOR_DIR "" CACHE PATH "Path to the Arduino-Emulator source tree")
if(ARDUINO_EMULATOR_DIR STREQUAL "")
    if(DEFINED ENV{ARDUINO_EMULATOR_DIR})
        set(ARDUINO_EMULATOR_DIR "$ENV{ARDUINO_EMULATOR_DIR}")
    endif()
endif()
if(ARDUINO_EMULATOR_DIR STREQUAL "")
    # Default: the Arduino-Emulator checkout next to the Arduino libraries folder.
    set(ARDUINO_EMULATOR_DIR "${CMAKE_SOURCE_DIR}/../../../Arduino-Emulator")
endif()
if(NOT EXISTS "${ARDUINO_EMULATOR_DIR}/CMakeLists.txt")
    message(STATUS "TinyJSON: Arduino-Emulator not found, examples are not built (set ARDUINO_EMULATOR_DIR)")
    return()
endif()

# Only the emulator library is needed: no examples, no tests, no HTTPS.
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(USE_HTTPS OFF CACHE BOOL "" FORCE)
add_subdirectory("${ARDUINO_EMULATOR_DIR}" arduino_emulator_build EXCLUDE_FROM_ALL)

foreach(name IN ITEMS BasicParsing NestedObjects StreamParsing FixedBufferWriter)
    # CMake does not compile .ino files, so each sketch is copied as a .cpp file.
    set(sketch ${CMAKE_CURRENT_BINARY_DIR}/${name}.cpp)
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/${name}/${name}.ino ${sketch} COPYONLY)
    add_executable(example_${name} ${sketch})
    target_link_libraries(example_${name} PRIVATE arduino_emulator TinyJSON)
    # As in the Arduino IDE: the sketch sees ARDUINO and the core's Arduino.h without including it.
    target_compile_definitions(example_${name} PRIVATE ARDUINO=10819)
    target_compile_options(example_${name} PRIVATE -include Arduino.h)
    target_compile_definitions(example_${name} PRIVATE TINYJSON_DESKTOP=1)   # exitOnDesktop() exits
    add_test(NAME example_${name}
             COMMAND sh -c "\"$<TARGET_FILE:example_${name}>\" < \"${CMAKE_CURRENT_SOURCE_DIR}/sample_input.json\"")
endforeach()
