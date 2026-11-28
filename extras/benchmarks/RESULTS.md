# Desktop throughput (Specification 11.5)

Build: g++ 13.3.0, -O3 -DNDEBUG, x86-64 Linux (same settings as CMAKE_BUILD_TYPE=Release).
Reproduce: cmake -S . -B build -DTINYJSON_BUILD_BENCHMARKS=ON && cmake --build build --target tinyjson_bench && ./build/extras/benchmarks/tinyjson_bench
Last measured: after the typed-target and Array changes (v0.15).

```
sizeof(Reader)=768 sizeof(Writer)=32

parse workload                          bytes   parse MB/s     allocs
small configuration (5 properties)         66         81.5          0
nested configuration (5 levels)            46         63.1          0
sensor object (20 properties)             292         88.0          0
array of 500 numbers                     2352         55.7          0
about 10 KB records                      7693         73.8          0

write: 500-number array + string member -> 2369 bytes at 315.1 MB/s
```

Parse rows include a counting handler on one path. Allocations are counted during one parse.
Not measured: AVR, RP2040 and ESP32 throughput (no hardware or simulator here); their RAM and flash are in README.md.
