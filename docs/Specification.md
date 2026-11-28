# TinyJSON --- Lightweight JSON Library for Arduino and Embedded C++

**Status:** Proposed specification  
**Version:** 0.33  
**Date:** 2026-11-28  
**Language baseline:** C++11  
**Primary goal:** Predictable, minimal RAM usage without requiring
dynamic allocation.

## 1. Purpose

TinyJSON is a small, header-only JSON parser and serializer for Arduino
and other embedded C++ environments.

Its central design principle is that JSON data does not need to be
represented as a heap-allocated object tree. Applications should be able
to process JSON directly from an input buffer or stream, and serialize
values directly to an output sink.

TinyJSON is intended for devices with very limited RAM, including AVR
boards with 2 KB SRAM, as well as RP2040, ESP32 and STM32 platforms.

### 1.1 Goals

-   Require no heap allocation in the core parser or writer.
-   Avoid building a DOM or mandatory token array.
-   Support incremental parsing from `Stream`-like sources.
-   Support zero-copy access to strings when parsing an existing buffer.
-   Provide convenient property lookup over an existing buffer.
-   Serialize directly to `Print`-like destinations or caller-provided
    buffers.
-   Keep memory use bounded and configurable.
-   Be portable C++11, header-only and independent of Arduino in its
    core.
-   Make optional functionality removable at compile time.

### 1.2 Non-goals

The initial release will not aim to provide:

-   A mutable DOM or general-purpose in-memory JSON object model.
-   Automatic allocation or ownership of strings.
-   JSONPath or query-language support.
-   Comments or non-standard JSON extensions by default.
-   MessagePack support.
-   Reflection-based automatic mapping of arbitrary C++ types.
-   Full compatibility with the ArduinoJson API.

## 2. Design overview

The library has two public interfaces, sharing one scanner core.

| Interface  | Purpose                                                                 | Memory model                                                                |
|------------|-------------------------------------------------------------------------|-----------------------------------------------------------------------------|
| `Reader` | Single-pass parser; delivers values to handlers registered by key path | Bounded parser state, nesting bits, per-path match state, one value buffer |
| `Writer`   | Incremental JSON serialization                                          | Bounded writer state and nesting bits                                       |

Conceptual data flow:

```text
Application
   |
   +-- Reader::on("battery.voltage", handler)   register paths (before parse)
   |
   +-- Reader::parse(input) --> scanner (one pass) --> handlers
   |                              input = buffer or stream
   |
   +-- Writer --> Sink (fixed buffer or Print)
```

The core must not require a document tree, token array, `String`, `std::string`, or heap allocation.

## 3. Platform and portability requirements

-   C++11 minimum.
-   Header-only implementation.
-   No mandatory Arduino headers in the core.
-   Arduino adapters may use `Stream` and `Print`.
-   Core input/output abstractions must also work with ordinary C++
    callbacks or small adapter classes.
-   No exceptions required.
-   No RTTI required.
-   No dependency on STL containers, dynamic strings or heap-backed
    abstractions.
-   Must compile with common AVR-GCC, GCC, Clang and ESP-IDF toolchains.

Arduino-specific adapters should be conditionally included so desktop
tests do not require the Arduino core.

## 4. Memory model

### 4.1 Allocation policy

Storage requested by the caller (a `String`, `std::string`, `std::vector` or `Array` target)
follows the STL allocator convention: an allocator is a template parameter with `value_type`,
`allocate(n)` and `deallocate(p, n)`. The default `Array` allocator wraps caller-owned storage,
`StaticBuffer` keeps its buffer inside the array, and the esp32-psram allocators work unchanged.
The core parser and writer never allocate.

The core parser and writer must not call `malloc`, `calloc`, `realloc`,
`new`, or allocate through Arduino `String`.

All variable-sized storage must be supplied by the application or
bounded at compile time.

Permitted storage:

-   Parser state held in the `Reader` session object.
-   A fixed-size nesting stack.
-   Caller-provided input or output buffers.
-   Caller-provided decoded-string buffers.
-   Application-owned result structures.

### 4.2 Nesting depth

Maximum nesting depth must be configurable at compile time.

Suggested default:

```cpp
#ifndef TinyJSON_MAX_DEPTH
#define TinyJSON_MAX_DEPTH 8
#endif
```

Exceeding the configured depth must return `JsonError::NestingTooDeep`;
it must never silently corrupt memory.

The implementation should use an iterative state machine rather than
recursive descent where practical, so stack usage is predictable.

### 4.3 Memory targets

These are design targets, not measured guarantees. Actual sizes depend
on compiler, ABI, pointer width and configuration.

  Component                                                       Initial target
  ----------------------------------------------- ------------------------------
  `Reader` object (path table and token state, defaults)               measured: 696 bytes, 64-bit
  `Writer` fixed state, excluding nesting stack                      8--24 bytes
  Nesting state                                     Ideally 1--2 bytes per level
  Heap allocations in core                                                     0

The project must publish measured `sizeof` results and stack/heap
measurements for each benchmark platform. Do not advertise unverified
byte counts.

## 5. JSON support and conformance

The parser and writer should support the JSON value types defined by RFC
8259:

-   Object
-   Array
-   String
-   Number
-   Boolean
-   Null

The implementation must handle:

-   Whitespace permitted by JSON.
-   Escaped quotation marks, reverse solidus and control characters.
-   `\uXXXX` escapes.
-   UTF-8 input and output.
-   Valid JSON number syntax, including exponent notation.
-   Nested objects and arrays.
-   Empty objects and arrays.

The default parser must reject comments, trailing commas, unquoted keys,
NaN and Infinity.

The implementation should distinguish syntactically valid JSON from
optional application-level conversion. For example, a valid JSON number
that is outside the range of `int32_t` must produce a conversion error
when requested as `int32_t`.

## 6. Public API

The names and signatures below define the intended API shape. Minor
adjustments are allowed during implementation, provided the memory and
behavior requirements remain intact.

### 6.1 Common types

```cpp
namespace TinyJSON {

enum class Type : uint8_t {
    ObjectStart, ObjectEnd, ArrayStart, ArrayEnd, String, Number, Boolean, Null
};

enum class Error : uint8_t {
    None,
    UnexpectedCharacter,
    UnexpectedEnd,
    InvalidNumber,
    InvalidEscape,
    InvalidUnicode,
    InvalidUtf8,
    NestingTooDeep,
    BufferTooSmall,
    TypeMismatch,
    OutOfRange,
    MissingValue,
    TrailingData,
    OutputError,
    InvalidState,
    Aborted,   // a handler returned false
    Timeout    // the source had no data within its timeout (not sticky)
};

struct Status {
    Error error;
    size_t position;
    bool ok() const { return error == Error::None; }
};

// Non-owning view. For JSON strings: the raw source bytes (escapes not decoded).
struct StringView {
    const char* data;
    size_t size;
    bool equals(const char* text) const;
};

}
```

`position` is the byte offset from the beginning of the input (decision D13).

### 6.2 Reader: single-pass path callbacks

`Reader` is the parse session. It owns the handler table and the per-path match state, and it reads its input exactly once.

Illustrative usage. Handlers are named callables: the reader keeps a reference to them.

```cpp
auto onVoltage = [](const TinyJSON::Value& v) {
    float volts = 0;
    if (v.as(volts)) processVoltage(volts);
};

auto onDevice = [](TinyJSON::StringView chunk, bool last) {
    // decoded UTF-8 chunks, at most TinyJSON_CHUNK_LENGTH bytes each
};

TinyJSON::Reader reader;
reader.on("battery.voltage", onVoltage);
reader.onString("device", onDevice);

TinyJSON::Status st  = reader.parse(source);            // any Source, e.g. ArduinoSource
TinyJSON::Status st2 = reader.parse(json, jsonLength);  // in-memory buffer
```

Requirements:

- **Single pass.** Each input byte is read once. There is no second scan and no whole-document buffer.
- **Path syntax.** Object keys are separated by the path separator `TinyJSON_PATH_SEPARATOR` (default `.`; for example `/` gives `battery/voltage`). It can be changed at run time with `setPathSeparator()`, outside a parse; registered paths are re-checked and a change that would make one invalid is refused. `[n]` addresses an exact array index, `[]` any index. The empty path `""` is the root value. Keys containing `.`, `[`, `]` or a backslash cannot be addressed in this version. Path strings are stored by pointer and must remain valid until the reader is destroyed or re-registered.
- **Registration.** `on()` and `onString()` are valid only outside a parse; during a parse they return `InvalidState`. Registering the same path twice returns `InvalidState`. More than `TinyJSON_MAX_PATHS` registrations (default 8) return `BufferTooSmall`. A malformed path returns `UnexpectedCharacter`.
- **Handler storage.** Handlers are stored by reference, with a function-pointer trampoline and an object pointer. No heap is used. The callable must be a named lvalue that outlives the parse. Passing a temporary (for example an inline lambda) is a compile error, so a dangling reference cannot happen silently.
- **Handler return.** A handler returns `void` or `bool`. Returning `false` aborts the parse; `parse()` returns `Error::Aborted`.
- **Containers.** A path that matches an object or array fires with `ObjectStart`/`ArrayStart` before its children, and with `ObjectEnd`/`ArrayEnd` when it closes. A path with `[]` fires once per matching element.
- **Value.** `Value` is a transient view, valid only during the callback. Methods: `type()`, `as(T&)`, `read(T&)`, `string()`, `decode(buf, cap)`, `decodedSize()`. Semantics as in decisions D6 to D10.
- **Scalars and short strings.** `on()` delivers numbers, literals and strings whose raw length is at most `TinyJSON_MAX_VALUE_LENGTH` (default 32). A longer value fails with `BufferTooSmall`. Buffer input and stream input both copy the raw bytes into the fixed value buffer.
- **Long strings.** `onString()` delivers decoded UTF-8 in chunks of at most `TinyJSON_CHUNK_LENGTH` bytes (default 16). Escape sequences and surrogate pairs are decoded before chunking, so they are never split. Chunk boundaries are byte positions: a multi-byte UTF-8 character can span two chunks. The last chunk has `last == true`; it may be empty.
- **Key matching** is incremental: decoded key bytes are compared with the current path segment as they arrive. Keys are not stored, so no key buffer is needed.
- **Unmatched values** are validated and skipped without storage.
- **Errors.** `parse()` returns the first error and its position. Callbacks that already ran are not rolled back. A successful status means the whole input was one valid JSON value; otherwise `TrailingData` is returned.
- **Timeouts.** A source returning `kTimeout` (-2) suspends the parser at that byte, with `Error::Timeout`. The partial token (a string escape, a number, a literal) is kept in the reader's state. `resume()` continues from that byte, so a timeout is allowed anywhere, including inside a number or an escape sequence. `parse()` always starts a new document. `resume()` without a suspended parse returns `InvalidState`.
- **Typed targets.** `on(path, target)` fills a variable instead of calling a handler: `float`, `double`, `int`, `long`, `String` (Arduino), `std::string` and `std::vector<E, A>` (behind their macros), and `Array<E, Alloc>`. Scalar targets keep the last matching value; vectors and arrays collect every match, and are cleared at each `parse()`. A conversion error ends the parse (history: v0.8 to v0.14).
- **Validation.** `Reader::validate(json, length)` checks a complete buffer without calling any handler. It is not available for streams, which cannot be rewound without buffering.
- **Memory.** The size of a `Reader` is dominated by its fixed tables: the path table (`TinyJSON_MAX_PATHS` entries), the per-path depth table, the value and chunk buffers, and the token state. Measured with defaults: `sizeof(Reader)` is 339 bytes on AVR (2-byte pointers) and 768 bytes on a 64-bit desktop build. `Writer` is 9 bytes, `BufferSink` 8 bytes, `Value` 5 bytes on AVR. Stack use from `-fstack-usage` on AVR: `Reader::run` 52 bytes, the largest frame; the deepest parse chain is about 150 bytes plus handler frames. These are static figures, not a run-time high-water mark (section 11.5). On RP2040 (4-byte pointers): `Reader` 488 bytes, `Writer` 16 bytes, `BufferSink` 16 bytes, `Value` 12 bytes. On ESP32: `Reader` 496 bytes, the others as on RP2040.

### 6.5 String decoding

JSON strings may contain escapes, so a raw source slice is not
necessarily the decoded string.

Provide an explicit caller-buffer API:

```cpp
size_t required = v.decodedSize();  // v: Value inside a handler

char decoded[32];
TinyJSON::Status status =
    v.decode(decoded, sizeof(decoded));
```

The exact return convention should make truncation and failure
unambiguous. A callback-based decoded-character interface is also
acceptable.

The core must not allocate a decoded string automatically.

For stream input, decoded characters are delivered through `onString()` chunks
or through the bounded value buffer. The lifetime of all views is defined in 6.2.

### 6.6 Writer: incremental serialization

`Writer` writes directly to a destination. It must not build an
intermediate JSON document or output string.

Illustrative usage:

```cpp
TinyJSON::Writer writer(output);

writer.beginObject();
writer.write("temperature", 21.5f);
writer.write("humidity", 62);
writer.write("device", "sensor1");
writer.endObject();

TinyJSON::Status status = writer.status();
```

Nested objects and arrays:

```cpp
writer.beginObject();

writer.beginObject("wifi");
writer.write("ssid", "MyNetwork");
writer.write("channel", 6);
writer.endObject();

writer.beginArray("values");
writer.write(10);
writer.write(20);
writer.write(30);
writer.endArray();

writer.endObject();
```

Required writer operations:

-   `beginObject()` and `beginObject(key)`
-   `endObject()`
-   `beginArray()` and `beginArray(key)`
-   `endArray()`
-   `write(key, value)` for object members
-   `write(value)` for array elements
-   `writeNull(key)` and `writeNull()`
-   `status()` and/or explicit error return values

The writer must:

-   Escape strings correctly.
-   Emit valid JSON numbers and literals.
-   Track comma placement and object key/value state.
-   Reject invalid call sequences.
-   Enforce maximum nesting depth.
-   Propagate output failures.
-   Avoid dynamic allocation.

Support a compact output mode by default. Pretty printing may be an
optional compile-time or runtime feature.

### 6.7 Output adapters

The core writer should target a small output abstraction, for example a
callable sink or adapter with a `write(data, length)` operation.

Provide optional adapters for:

-   Arduino `Print`.
-   Caller-provided character buffer.
-   `FILE*` or standard C++ streams only if they can be added without
    burdening embedded builds.

A fixed-buffer adapter must detect insufficient capacity and return
`BufferTooSmall`; it must never overrun the buffer.

## 7. Typed structure mapping

Typed mapping is a convenience layer, not a requirement for the parser
core.

The initial release should avoid complex reflection or large template
machinery. A small explicit mapping mechanism may be added after the
core API is stable.

Desired usage:

```cpp
struct Config {
    float volume;
    uint32_t sampleRate;
    bool enabled;
};

Config config;

TinyJSON::Reader doc;
TinyJSON::parse(doc, config,
    "volume",     &Config::volume,
    "sampleRate", &Config::sampleRate,
    "enabled",    &Config::enabled
);
```

Requirements:

-   Assign only fields that are present and valid.
-   Define behavior for missing fields.
-   Report conversion errors.
-   Do not allocate.
-   Support a small, documented set of scalar member types initially.
-   Do not require RTTI or runtime reflection.

This feature should be postponed if it materially increases code size or
compile time.

## 8. Configuration options

All optional features should be removable at compile time.

Suggested configuration macros:

```cpp
#define TinyJSON_MAX_DEPTH 8
#define TinyJSON_ENABLE_UNICODE 1
#define TinyJSON_ENABLE_FLOAT 1
#define TinyJSON_ENABLE_PRETTY_PRINT 0
#define TinyJSON_ENABLE_ARDUINO 1
```

The final configuration mechanism should avoid inconsistent macro
definitions across translation units. A configuration header or template
configuration type may be preferable.

Disabling floating-point support must not prevent integer-only parsing
and serialization.

Additional configuration (section 6.2): `TinyJSON_MAX_PATHS` (default 8, maximum number
of registered paths) and `TinyJSON_MAX_VALUE_LENGTH` (default 32, bytes for scalars and
short strings delivered by `on()`).

## 9. Error handling

The library must provide deterministic, allocation-free error reporting.

Requirements:

-   Every parse operation returns a status.
-   Errors identify a category and, where possible, a byte position.
-   A failed parse is reported as an error. Handlers that already ran are not rolled back (section 6.2).
-   The parser must distinguish unexpected end-of-input from invalid
    syntax.
-   The writer must report output failures and invalid call sequences.
-   Conversion errors must be distinguishable from syntax errors.
-   No exceptions are required.

The library should document whether parsing stops at the first error and
whether trailing non-whitespace data is rejected. The default should
reject trailing data after a complete top-level value.

## 10. Security and robustness

JSON input is untrusted data. The implementation must:

-   Enforce maximum nesting depth.
-   Check all buffer bounds and integer arithmetic.
-   Reject malformed UTF-8 if strict UTF-8 validation is enabled.
-   Reject invalid escape sequences and malformed surrogate pairs.
-   Detect numeric overflow and underflow according to documented
    conversion rules.
-   Avoid unbounded recursion and unbounded allocation.
-   Never write beyond caller-provided buffers.
-   Handle empty input and truncated input safely.
-   Avoid assuming that input is null-terminated when a length is
    supplied.

Fuzz testing should cover the parser entry points (`Reader::parse`) and conversion routines.

## 11. Testing and benchmark plan

### 11.1 Functional tests

Test at least:

-   All JSON primitive types.
-   Empty objects and arrays.
-   Nested objects and arrays.
-   Escaped strings and Unicode escapes.
-   UTF-8 input.
-   Negative, fractional and exponent-form numbers.
-   Integer boundaries and overflow.
-   Missing keys and array indices.
-   Truncated input.
-   Invalid commas, colons and delimiters.
-   Excessive nesting.
-   Trailing data.
-   Writer state errors.
-   Output buffer exhaustion.

Use a standard JSON conformance corpus where practical, with expected
behavior documented for unsupported extensions.

### 11.2 Benchmark platforms

-   ATmega328P Arduino UNO (2 KB SRAM).
-   RP2040.
-   ESP32.
-   ESP32-S3.
-   Desktop Linux for throughput and fuzz testing.

### 11.3 Comparison libraries

Compare against:

-   ArduinoJson 7.
-   ArduinoJson 6 where useful for fixed-capacity comparisons.
-   Arduino_JSON.
-   jsmn for tokenizer baseline.

Compare equivalent tasks and document API differences. Include
ArduinoJson streaming/filtering approaches where appropriate rather than
comparing only against full DOM parsing.

### 11.4 Benchmark documents

  Workload                                 Purpose
  ---------------------------------------- --------------------------------
  Small configuration, 5 properties        Typical embedded configuration
  Nested configuration, 5 levels           Nesting overhead
  Sensor object, 20 properties             Common telemetry
  Array of 500 numbers                     Sequential processing
  10 KB HTTP response                      Large input
  Stream input larger than available RAM   Incremental parsing

### 11.5 Metrics

Measure separately:

-   Static RAM and object sizes.
-   Stack high-water mark.
-   Heap allocation count and peak heap usage.
-   Flash/code size.
-   Parse throughput.
-   Serialization throughput.
-   Time for repeated property lookup.
-   Maximum supported input size under each memory model.

Publish compiler, optimization flags, library versions, board/core
versions and test inputs. Do not claim a universal memory advantage;
report measured results for each workload.

### 11.6 Desktop build and automated tests (CMake)

The desktop build is part of the deliverable. It lets every change be checked on a host without
Arduino hardware.

Requirements:

- **Toolchain.** CMake 3.10 or newer, C++11 (`cxx_std_11`). No external dependencies: the test
  harness is part of the repository, and nothing is downloaded at configure or build time.
- **Library target.** The root `CMakeLists.txt` defines an `INTERFACE` target `TinyJSON` with
  `src/` as its include directory. Applications use it with `target_link_libraries(app PRIVATE TinyJSON)`.
- **Options.**
  - `TINYJSON_BUILD_TESTS`: builds the tests and desktop examples. Default ON when the project is
    the top-level one, OFF when it is included with `add_subdirectory()`.
  - `TINYJSON_SANITIZE`: builds the tests with AddressSanitizer and UndefinedBehaviorSanitizer.
    Default OFF.
- **Test executable.** `tinyjson_tests` is built from the `.cpp` files in `test/`, including `test/main.cpp`, compiled with
  `-Wall -Wextra -Wpedantic`. It prints each test and its result, and returns a non-zero exit code
  if any check fails.
- **CTest integration.** The test executable and each desktop example that self-checks are
  registered with `add_test()`. The suite runs with `ctest --output-on-failure`.
- **Desktop examples.** `examples/` builds the Arduino examples on the desktop against the Arduino-Emulator library. They
  return non-zero on failure, so they run as tests.
- **Required coverage.**
  - Reader: path matching for keys, `[n]` and `[]`; nested objects and arrays; container callbacks
    before and after their children; `onString()` chunks split across input chunks; abort (`false`
    from a handler); timeout and resume; trailing data; error positions.
  - Writer: nesting, comma and key state, escaping, number formats, output-buffer exhaustion,
    invalid call sequences, sticky errors.
  - Conversions and numbers: integer boundaries and overflow, float parsing and formatting.
  - Strings: escapes, `\uXXXX` including surrogate pairs, invalid UTF-8.
  - Memory: a counting `operator new` in the test binary. Parsing and writing must perform zero heap
    allocations, or the test fails.
  - Fuzzing: a deterministic mutation fuzzer with a fixed seed and iteration count runs in the normal
    suite. It must not crash, hang, or trip a sanitizer. Longer runs are a separate manual target.
- **Sanitizers.** The suite must pass with `TINYJSON_SANITIZE=ON`.
- **Compilers.** GCC and Clang, with C++11 and with the newest standard they support.
- **Arduino compile check.** Not part of CTest. The examples are compiled with `arduino-cli` for at
  least `arduino:avr:uno`, and for one 32-bit board (RP2040 or ESP32) in CI.

Acceptance command sequence:

```sh
cmake -S . -B build -DTINYJSON_SANITIZE=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

## 12. Proposed source layout

```text
TinyJSON/
  src/
    TinyJSON.h             umbrella include (the only top-level header)
    TinyJSON/
      Config.h             configuration macros and defaults
      Types.h              Type, Error, Status, StringView, Value basics
      Input.h              Source, BufferSource, StreamSource<T>
      Output.h             Sink, BufferSink
      Scanner.h            cursor, UTF-8, string decoder (token state lives in Reader.h)
      Convert.h            scalar conversions
      Array.h              Array<T, Alloc> target; ExternalBuffer and StaticBuffer allocators
      Reader.h           Reader session: on(), onString(), parse(), validate()
      Writer.h             Writer over a Sink
      Arduino.h            Stream / Print adapters (Arduino only)

  examples/
    BasicParsing/          Arduino sketches
    PathCallbacks/
    StreamParsing/
    NestedObjects/
    FixedBufferWriter/
    desktop/               desktop programs built and run by CMake

  test/
    CMakeLists.txt
    main.cpp               built-in test runner
    test_*.cpp

  CMakeLists.txt
  library.properties
  README.md
```

Keep the headers small and independently includable. Arduino adapters must not leak Arduino
dependencies into desktop builds.

## 13. Development phases

### Phase 1 --- Parser core

-   Implement iterative parser state machine.
-   Support complete JSON syntax and bounded nesting.
-   Add buffer input.
-   Add path callback engine (single pass, key path matching).
-   Add error codes and byte positions.
-   Establish host unit tests and fuzzing.

### Phase 2 --- Stream input

-   Add incremental input abstraction.
-   Add Arduino `Stream` adapter.
-   Define string view lifetime and long-string behavior (section 6.2).
-   Verify parsing without storing the complete input.

### Phase 3 --- Reader view

-   Add `Reader` session with buffer and stream input.
-   Implement path matching for object keys, `[n]` and `[]`.
-   Add scalar conversions and explicit string decoding.
-   Test nested path matching, chunked strings, abort and timeout.

### Phase 4 --- Writer

-   Add incremental serializer.
-   Add object/array state handling.
-   Add Arduino `Print` adapter and fixed-buffer output.
-   Test escaping, numeric formatting and output failures.

### Phase 5 --- Optimization and release

-   Measure AVR RAM and flash use.
-   Optimize common integer and key-comparison paths.
-   Add RP2040 and ESP32 benchmarks.
-   Reader limitations and API stability.
-   Publish examples and comparison results.

Typed structure mapping and optional pretty printing should be
considered after the core is stable.

## 14. Acceptance criteria for the first release

A first release is acceptable when:

1.  The parser handles the supported RFC 8259 syntax and rejects
    malformed input safely.
2.  Buffer parsing and stream parsing work without heap allocation in
    the core.
3.  Single-pass parsing can process an input larger than available RAM,
    subject to bounded string handling.
4.  `Reader` delivers values for nested key paths in a single pass,
    without constructing a DOM.
5.  The writer serializes directly to an output sink without an
    intermediate document.
6.  All variable-sized buffers are caller-owned or compile-time bounded.
7.  Maximum nesting depth is enforced.
8.  Unicode escape handling and numeric conversion are tested.
9.  The project builds on AVR, RP2040, ESP32 and desktop C++11
    toolchains.
10. Benchmarks report actual RAM, stack, heap, flash and timing results.
11. The desktop CMake build and the CTest suite pass, including with sanitizers (section 11.6).

## 15. Positioning

TinyJSON should be positioned as a **small, predictable-memory JSON
reader and writer for embedded C++**, not as a drop-in replacement for
every feature of ArduinoJson.

Its primary differentiators are:

-   No mandatory DOM.
-   No mandatory token array.
-   No mandatory heap allocation.
-   Incremental stream processing.
-   Single-pass path callbacks (no DOM, no second scan).
-   Direct serialization.
-   Configurable, bounded memory consumption.

The most important proof point is successful parsing and serialization
on an ATmega328P-class device, with measured RAM usage and no heap
allocation in the core.

## 16. Decisions in force

Decisions D1 to D5 and D12 of v0.2 are superseded by section 6.2 and removed.
The decisions below remain in force.

- **D6 Errors.** `Error::InvalidState` is added for invalid writer call sequences. `Value::read(T&)` returns an `Error` so that a missing key (`MissingValue`) is distinct from a type or range problem. `as()` returns `bool` for convenience.
- **D7 Conversions.**
  - Integers require integer syntax (`-?digits`). `1.0` or `1e3` into an integer type gives `TypeMismatch`.
  - Out-of-range integers, and floats whose magnitude exceeds the target range, give `OutOfRange`.
  - Floats are computed in `double` and are not guaranteed correctly rounded.
    Measured on 20,000 random decimals: `float` results are bit-exact against correctly rounded values;
    `double` results differ in about 35% of cases, by at most 4 ulp.
  - Booleans convert only from `true`/`false`; `null` converts to nothing (`TypeMismatch`).
  - Float conversions are compiled only when `TinyJSON_ENABLE_FLOAT` is 1.
- **D8 Configuration.** `Config.h` supplies defaults: `TinyJSON_MAX_DEPTH` 8 (1..200), `TinyJSON_MAX_PATHS` 8 (1..32), `TinyJSON_MAX_VALUE_LENGTH` 32, `TinyJSON_CHUNK_LENGTH` 16, `TinyJSON_PATH_SEPARATOR` `'.'`, `TinyJSON_ENABLE_UNICODE` 1, `TinyJSON_ENABLE_FLOAT` 1, `TinyJSON_STRICT_UTF8` 1, `TinyJSON_ENABLE_STD_STRING` 0, `TinyJSON_ENABLE_STD_VECTOR` 0, `TinyJSON_ENABLE_ARDUINO` 1. With `TinyJSON_ENABLE_UNICODE` 0, `\u` escapes are syntax-checked by the scanner but `decode()` returns `InvalidUnicode`.
- **D9 Writer overloads.** Overloads exist for `bool`, `int`, `unsigned`, `long`, `unsigned long`, `long long`, `unsigned long long`, `float`, `double` (if enabled), `const char*` and `StringView`, each with and without a key. Floats are written with at most 6 fractional digits (trailing zeros trimmed); magnitudes below 1e-6 or at/above 1e12 use exponent form (`1.5e-7`). NaN and infinities give `InvalidNumber`.
- **D10 Writer strings.** a double quote, a backslash and control characters are escaped (`\n`, `\t`, etc., otherwise `\u00XX`). With strict UTF-8, invalid input gives `InvalidUtf8`.
- **D11 Writer state.** Errors are sticky: the first error is kept and later calls are no-ops. `status().position` is the output byte count at the time of the error. Pretty printing is not implemented.
- **D13 Positions.** `Status::position` and error positions are byte offsets from the start of the input (buffer or stream), counted from 0.
- **D17 Namespace.** `TinyJSON.h` ends with `using namespace TinyJSON;` unless `NO_TINYJSON_NAMESPACE` is defined before the include.
- **D14 Core dependencies.** The core uses only `<stddef.h>` and `<stdint.h>`. No STL headers, no RTTI, no exceptions.
- **D15 Testing.** Host tests are C++11 and use a small built-in harness (no external download). Allocation is verified by counting global `operator new` calls inside the test binary (must be zero during parse and write). A deterministic mutation fuzzer covers the parser and `Reader`. Benchmarks and AVR/ESP RAM measurements are deferred; AVR compilation is checked with `arduino-cli`.
- **D16 Layout.** See section 12. `src/TinyJSON.h` is the only top-level header; the rest live in `src/TinyJSON/` without the `TinyJSON` prefix. Desktop build: root `CMakeLists.txt` with an `INTERFACE` target `TinyJSON`, options `TINYJSON_BUILD_TESTS` and `TINYJSON_SANITIZE`, tests run through `ctest`.

## 17. Revision history

- **v0.1.** Initial proposal: event-based reader, non-owning `Document` lookup, writer.
- **v0.2.** Decisions on scratch buffers, raw strings, containers, input adapters, conversions, configuration, writer format and layout.
- **v0.3.** The event API and whole-buffer `Document` lookup are replaced by single-pass path callbacks on `Document` (section 6.2). Reasons: avoid scanning the input more than once and avoid holding the whole document. Key scratch is removed because keys are matched as they stream. Partial callbacks on error are accepted, with `validate()` offered for buffers only. Timeouts are distinct from end of input (`Error::Timeout`). `Writer` keeps the `Writer(Sink&)` session style.
- **v0.4.** The read side is named `Reader`, mirroring `Writer` (`Reader` for input, `Writer` for output). Section 11.6 adds the desktop CMake build, the CTest suite and its required coverage.
- **v0.5.** Implementation-driven amendments. Handlers must be named lvalues (temporaries do not compile). `resume()` works after a timeout at any byte, including inside a number or an escape sequence; the first draft of the timeout rule (between tokens only) was rejected in favour of this. Chunk boundaries are byte positions. `Reader::validate()` is the static buffer check. `TinyJSON_CHUNK_LENGTH` is added. `ArduinoSource` maps a Stream timeout to `kTimeout`; Arduino streams have no end-of-input signal, so finite input should use `BufferSource` or a custom source. The Reader memory target of 16 to 40 bytes is replaced by a measured figure.
- **v0.6.** Desktop throughput benchmark added (`extras/benchmarks/`, opt-in CMake option `TINYJSON_BUILD_BENCHMARKS`), with results in `RESULTS.md`: parse 40 to 75 MB/s on desktop, zero heap allocations per parse, write about 240 MB/s. AVR and ESP32 timing are not measured. Acceptance criterion 10 is met for RAM, stack (static), heap and flash; timing only on desktop.
- **v0.7.** Conformance corpus (RFC 8259 valid and invalid cases, byte order mark rejected), integer and float boundary tests, a 300,000-element (about 2 MB) stream parsed with zero heap allocations, a manual long fuzzer (`tinyjson_fuzz`, four million iterations over four seeds under AddressSanitizer and UBSan, no errors), and strict C++11 compilation (`-pedantic-errors -Werror`) with exceptions and RTTI disabled. Config macros compile in their non-default settings. Near DBL_MAX, float parsing is not correctly rounded (D7).
- **v0.8.** Typed targets. `Reader::on(path, target)` accepts `float`, `double`, `int`, `long` (and their platform equivalents such as `int32_t`), `String` (Arduino), `std::string` and `std::vector<E>` (the last two behind `TinyJSON_ENABLE_STD_STRING` and `TinyJSON_ENABLE_STD_VECTOR`). A scalar target keeps the last matching value; a vector collects every matching value and is cleared at each `parse()`. A conversion error (`TypeMismatch`, `OutOfRange`) ends the parse. Handlers keep their existing form; the handler overload is constrained so the two do not compete. Integers convert by size and signedness, so `int` works on 16-bit (AVR) and 32-bit (ESP32, RP2040) targets alike. Typed targets of `String` and `std::vector` allocate; scalar targets and handlers do not.
- **v0.9.** Array targets. `Array<T>` is a fixed-capacity target. Its storage is either caller-owned (`Array<T>(buf, n)`) or obtained from a caller-supplied `Allocator` (`Array<T>(alloc, n)`), released when the Array is destroyed. `ArenaAllocator<N>` serves requests from a buffer inside the object and never touches the heap. The Reader clears the array at each `parse()`, and `size()` reports the number of stored values, including after an error. A value beyond the capacity ends the parse with `BufferTooSmall`. `std::vector<E, A>` accepts any allocator type `A`. The core itself does not allocate (section 4.1): an allocator is only called for storage the caller asked for.
- **v0.10.** The examples build and run on the desktop: `examples/CMakeLists.txt` compiles each Arduino sketch against a small stand-in for the Arduino core (`examples/shim/`). `Serial` reads stdin, and end of input ends the program. Each example runs as a CTest test. The separate desktop example program was removed.
- **v0.11.** The examples build against the Arduino-Emulator library (`ARDUINO_EMULATOR_DIR`) instead of a custom stand-in. Each sketch is compiled with `ARDUINO` defined and the core header included, as in the Arduino IDE. The examples run the sketch's `setup()` once and `loop()` a fixed number of times, through a `main()` that replaces the emulator's weak one. Serial reads stdin; at end of input the reads return -1 (a timeout), so the programs finish.
- **v0.12.** Allocators follow the C++ STL convention. `Array<T, Alloc>` takes an STL-style allocator as a template parameter (`value_type`, `allocate(n)`, `deallocate(p, n)`), and so does `std::vector<E, A>`. The default `ExternalBuffer<T>` wraps caller-owned storage, `StaticBuffer<T, N>` keeps its buffer inside the array, and `std::allocator<T>` works unchanged. The earlier virtual `Allocator` base and `ArenaAllocator` are removed. An allocator that returns 0 leaves the array with capacity 0.
- **v0.13.** The STL allocator convention is used by the esp32-psram library (`AllocatorPSRAM<T>`, `AllocatorOnlyPSRAM<T>`), so these work as `Array` and `std::vector` allocators without changes. Verified by compiling for the ESP32 core. The examples do not use them, since they need the ESP32 headers.
- **v0.14.** `Array<T, Alloc>(n)` takes the capacity alone and default-constructs the allocator, as `std::vector<T>(n)` does. `Array<T, Alloc>(alloc, n)` remains for allocators with state.
- **v0.15.** Documentation brought up to date: the layout lists `Array.h`; D8 names `Config.h` and all configuration macros; section 6.2 has the typed-target requirements; section 4.1 describes the allocator convention.
- **v0.16.** README reviewed against the code: sizes and stack frames re-measured (AVR `Reader` 339 bytes, desktop 768 bytes, `Reader::run` 52 bytes stack), desktop throughput re-run, error table completed, and the PSRAM example corrected to register each path once.
- **v0.17.** `exitOnDesktop()` (`TinyJSON/Desktop.h`, included by `TinyJSON.h`): a no-op on boards, and `exit(0)` when `TINYJSON_DESKTOP` is defined. The examples call it when their work is done, so the desktop builds end without a driver file. `examples/desktop_main.cpp` is removed.
- **v0.18.** Licensed under the MIT License (`LICENSE`). Repository files: `.github/` (CI and issue templates) and the README badges.
- **v0.19.** CI replaced by a Doxygen build on every push (`.github/workflows/doxygen.yml`, Doxygen 1.9.8, configured by `Doxyfile` from `README.md`, `Specification.md` and `src/`). The HTML is uploaded as a workflow artifact.
- **v0.20.** Every public class and struct has a Doxygen description (`///` comments with a brief line, in the headers). The `detail` namespace is excluded from the generated docs. `.gitignore` added for build output, generated docs and editor files.
- **v0.21.** Nesting depth is a template parameter of the reader and writer types (named BasicReader and BasicWriter, with a default depth taken from TinyJSON_MAX_DEPTH). Reader and Writer are typedefs for the defaults. The depth sizes the fixed tables, so a deeper type uses more memory. The default is unchanged (AVR Reader 339 bytes).
- v0.22: Code review of the library, the examples and the tests. Fixes: `override` on all virtual overrides; sign-safe array sizes in `Reader` and `Writer`; compile-time checks for `TinyJSON_MAX_VALUE_LENGTH` and `TinyJSON_CHUNK_LENGTH` (at least 1); `StreamParsing` reports a completed document instead of printing it as "error 0". Evidence: differential tests against Python (6,000 random valid and mutated documents: no disagreement except the intended rejection of malformed surrogate escapes, spec 10; 5,000 random strings round-tripped through the Writer; 4,000 escaped strings decoded identically), and measured number accuracy (see D7).
- **v0.23.** The specification moved to `docs/Specification.md` (Doxygen input and README links updated). A stream of documents is parsed with repeated `parse(source)` calls: a byte looked at by the end of one document is kept for the next call. Found by running `StreamParsing` on a Raspberry Pi Pico-class RP2040 board (Viyalab Mizu): two documents in a row lost the first byte of the second.
- v0.24: Documentation restructured. The README is a short entry page; the chapters are in docs/ (reader, arrays, streams, writer, errors, configuration, memory, limitations, building, arduino). The Doxygen input covers the README and those chapters; this specification is linked from the README instead.
- v0.25: Documentation reviewed against the code. The writer document gained a usage example and the value rules; the limitations document lists the current restrictions; the Arduino document covers the boards that were run or compiled; the building document covers benchmarks and the Doxygen build.
- v0.26: Object sizes on RP2040 measured and added to the memory document and the spec.
- v0.27: ESP32 tested on hardware (a DevKit with a CP2102 bridge): all four examples run with the same results as on the RP2040, including the two-document stream. ESP32 object sizes added.
- v0.28: Arduino Nano (CH340, old bootloader) tested on hardware: all four examples run. The README drops the C++11 and Docs badges and lists the complete desktop test suite in its overview.
- v0.29: The documentation chapters moved from docs/ to the GitHub wiki (https://github.com/pschatzmann/TinyJSON/wiki), each without its duplicated title. The README links to the wiki; this specification stays in docs/ and is linked from the README.
- v0.30: The Doxygen workflow deploys the HTML to a `doxygen` branch on pushes to `main`, as arduino-audio-tools does. Every push builds the docs; the HTML is also uploaded as an artifact.
- v0.31: `.github/FUNDING.yml` copied from arduino-audio-tools (Buy Me a Coffee and PayPal links).
- v0.32: The path separator is configurable: `TinyJSON_PATH_SEPARATOR` (default `.`). It must not be `[`, `]`, a backslash or NUL. A separate test executable covers the `/` separator.
- v0.33: `Reader::setPathSeparator(char)` changes the separator at run time (outside a parse). Registered paths are re-checked; a change that would make one invalid is refused. `pathSeparator()` returns the current value.

