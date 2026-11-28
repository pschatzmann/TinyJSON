# Memory

Measured sizes of the objects, with the default configuration:

| Object       | AVR (Uno, 2-byte pointers) | RP2040 (Cortex-M0+, 4-byte pointers) | ESP32 (Xtensa, 4-byte pointers) | Desktop (x86-64) |
|--------------|-----------------------------|--------------------------------------|---------------------------------|------------------|
| `Reader`     | 339 B                       | 488 B                                | 496 B                           | 768 B            |
| `Writer`     | 9 B                         | 16 B                                 | 16 B                            | 32 B             |
| `BufferSink` | 8 B                         | 16 B                                 | 16 B                            | 32 B             |
| `Value`      | 5 B                         | 12 B                                 | 12 B                            | 24 B             |

The sizes come from the compiler (AVR, RP2040 and ESP32 builds of a probe sketch). The parser allocates
nothing. `String`, `std::string`, `std::vector` and `Array` with a heap-backed allocator allocate
for their own storage; `Array` with caller storage, `StaticBuffer` or `ExternalBuffer` does not.

Stack use (static frame sizes from `-fstack-usage`, AVR, `-Os`): the parser loop
`Reader::run` is 52 bytes, the floating-point conversion 45 bytes, `enterValue` 34 bytes,
the integer conversion 32 bytes, and the token and string steps 16 to 22 bytes each. The
deepest parse chain is estimated at roughly 150 bytes plus your handler frames. These are
compile-time figures; no AVR simulator was available to measure a run-time high-water mark. Flash use depends on the sketch (the examples are
5 to 14 KB on an Uno).

## Throughput

Desktop figures (Release, x86-64) are in `extras/benchmarks/RESULTS.md`: parse throughput
is about 55 to 90 MB/s depending on the workload, with no heap allocations. Writing runs
at about 315 MB/s. Build the benchmark with `-DTINYJSON_BUILD_BENCHMARKS=ON`. AVR and ESP32
throughput is not measured.
