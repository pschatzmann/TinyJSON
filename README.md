# TinyJSON

[![Arduino Library](https://img.shields.io/badge/Arduino-Library-blue.svg)](https://www.arduino.cc/reference/en/libraries/)
[![CMake](https://img.shields.io/badge/CMake-Supported-blue.svg)](https://github.com/pschatzmann/TinyJSON/blob/main/CMakeLists.txt)
[![License: MIT](https://img.shields.io/badge/License-MIT-green.svg)](https://github.com/pschatzmann/TinyJSON/blob/main/LICENSE)

A small, header-only JSON reader and writer for Arduino and embedded C++ (C++11).

- **Single pass:** values are delivered as they are read; the document never has to fit in RAM.
- **Typed targets:** pass a variable and it is filled, or pass a handler for more control.
- **No heap** for scalar targets, handlers and the parser; output goes to a buffer or a `Print`.
- **Resumable:** a stream timeout suspends the parser; `resume()` continues.
- **Complete desktop test suite:** the RFC 8259 corpus, boundary tests, typed targets, streams, the writer,
  mutation fuzzing and sanitizer runs, all built and run on the desktop with `ctest` (see [Building and testing](https://github.com/pschatzmann/TinyJSON/wiki/Building-and-Testing)).

## Quick start

Reading:

```cpp
#include <TinyJSON.h>

const char json[] = "{\"battery\":{\"voltage\":3.7},\"readings\":[{\"t\":21.5},{\"t\":22.0}]}";

float voltage = 0;
float lastReading = 0;

Reader reader;
reader.on("battery.voltage", voltage);
reader.on("readings[].t", lastReading);   // keeps the last matching value

Status status = reader.parse(json, sizeof(json) - 1);
```

Writing:

```cpp
char out[96];
BufferSink sink(out, sizeof(out));
Writer writer(sink);
writer.beginObject();
writer.write("device", "sensor1");
writer.beginArray("values");
writer.write(10);
writer.write(20);
writer.endArray();
writer.endObject();
```

## Documentation

- [Reader](https://github.com/pschatzmann/TinyJSON/wiki/Reader): paths, typed targets, handlers and nesting depth
- [Arrays](https://github.com/pschatzmann/TinyJSON/wiki/Arrays): arrays, allocators and ESP32 PSRAM
- [Streams](https://github.com/pschatzmann/TinyJSON/wiki/Streams): timeouts, `resume()` and endless documents
- [Writer](https://github.com/pschatzmann/TinyJSON/wiki/Writer): writing JSON
- [Errors](https://github.com/pschatzmann/TinyJSON/wiki/Errors): error codes
- [Configuration](https://github.com/pschatzmann/TinyJSON/wiki/Configuration): configuration macros
- [Memory and throughput](https://github.com/pschatzmann/TinyJSON/wiki/Memory-and-Throughput): sizes, stack use and benchmarks
- [Limitations](https://github.com/pschatzmann/TinyJSON/wiki/Limitations): what is not supported
- [Arduino](https://github.com/pschatzmann/TinyJSON/wiki/Arduino): boards, examples and the desktop emulator
- [Building and testing](https://github.com/pschatzmann/TinyJSON/wiki/Building-and-Testing): desktop build, tests and fuzzing
- [Specification](https://github.com/pschatzmann/TinyJSON/blob/main/docs/Specification.md): design, decisions and history
- [Class documentation (Doxygen)](https://pschatzmann.github.io/TinyJSON/annotated.html): every class and struct, built on each push

## Arduino Installation

You can download the library as a zip file and use Sketch -> Include Library -> Add .ZIP Library.
Or clone the project into your Arduino libraries folder:

```
cd ~/Documents/Arduino/libraries
git clone https://github.com/pschatzmann/TinyJSON.git
```

We recommend git: you update to the latest version with `git pull` in the project folder.
Then include the library in your sketch with `#include <TinyJSON.h>`. The examples are under
File -> Examples -> TinyJSON. See [the Arduino page](https://github.com/pschatzmann/TinyJSON/wiki/Arduino) for the boards and the
desktop emulator, and [the building page](https://github.com/pschatzmann/TinyJSON/wiki/Building-and-Testing) for building and testing on the desktop.

## License

TinyJSON is released under the [MIT License](LICENSE). Copyright (c) 2026 Phil Schatzmann.
