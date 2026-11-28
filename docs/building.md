# Building and testing on the desktop

```sh
cmake -S . -B build -DTINYJSON_SANITIZE=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

The suite covers the RFC 8259 corpus, integer and float boundaries, typed targets, a 2 MB
stream parsed with bounded memory, and mutation fuzzing. A longer fuzz run is a separate
target, not run by `ctest`:

```sh
./build/test/tinyjson_fuzz 1000000 7    # iterations, seed
```

`TINYJSON_BUILD_TESTS` (on by default for the top-level project) builds the tests and
the four Arduino examples. The examples build on the desktop against the
[Arduino-Emulator](https://github.com/pschatzmann/Arduino-Emulator) library, which provides
`Serial` (stdin/stdout), `String`, `Print` and the Arduino API. Point CMake at the emulator
with `-DARDUINO_EMULATOR_DIR=<path>` (or the `ARDUINO_EMULATOR_DIR` environment variable).
Without it the examples are skipped; the default is the sibling folder `../../../Arduino-Emulator`.

## Benchmarks and documentation

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DTINYJSON_BUILD_BENCHMARKS=ON
cmake --build build --target tinyjson_bench
./build/extras/benchmarks/tinyjson_bench
```

The API reference is built with Doxygen (1.9.8 is used in CI): `doxygen Doxyfile`
writes it to `docs/html/`. The Doxygen input covers the README and the chapters in `docs/`;
the design specification is linked from the README instead.

