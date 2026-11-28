# Arrays

A path ending in `[]` matches every element. To collect them, pass an array as the target.
Several forms are available; the table at the end compares them.

### `Array<T>` with caller-owned storage

No heap is used. You declare the buffer, and `Array` tracks how many values it holds:

```cpp
float temps[8];
Array<float> readings(temps, 8);
reader.on("readings[].t", readings);

Status status = reader.parse(json, length);
for (size_t i = 0; i < readings.size(); ++i) {
    process(readings[i]);
}
```

- `size()` is the number of stored values. It is valid after `parse()` returns, even after
  an error, and counts the values stored before the error.
- `capacity()` is the storage size. A value beyond it ends the parse with `BufferTooSmall`.
- Each `parse()` clears the array first, so `size()` always describes the latest parse.
- `operator[](i)` requires `i < size()`. It is not checked, so the access costs the same as
  a plain array.
- `append(value)` adds a value by hand; it returns `false` when the array is full.

### `Array<T, Alloc>` with an STL allocator

The second template parameter is an allocator, as in the C++ standard library. Any STL
allocator works, including `std::allocator<T>`. The array requests its storage when it is
created and returns it when it is destroyed:

```cpp
Array<float, std::allocator<float> > readings(16);
reader.on("readings[].t", readings);

// Heap-free: the buffer lives inside the array object.
Array<float, StaticBuffer<float, 16> > fixed(16);
```

- `Array<float>` (no second argument) uses `ExternalBuffer<float>`, the caller-storage form
  shown above.
- `StaticBuffer<T, N>` keeps its buffer inside the object, so it never touches the heap.
  `T` must be a plain value type such as `int32_t`, `float` or `double`.
- `Array<T, Alloc>(n)` default-constructs the allocator, as `std::vector<T>(n)` does. An
  allocator with state (such as `StaticBuffer`'s buffer, or a pool handle) is passed as the
  first argument instead: `Array<T, Alloc>(alloc, n)`.
- An allocator must provide `value_type`, `allocate(n)` returning `T*` (or 0 when it has no
  room), and `deallocate(p, n)`. The array keeps its own copy of the allocator.
- If `allocate()` returns 0, `capacity()` is 0 and the parse ends with `BufferTooSmall`.
- An STL allocator that throws on failure (`std::allocator`) propagates the exception.

### ESP32 PSRAM

The allocators of the [esp32-psram](https://github.com/pschatzmann/esp32-psram) library
follow the same STL interface, so they plug in directly. Their storage is external
PSRAM, which keeps large arrays out of the internal RAM:

```cpp
#define TinyJSON_ENABLE_STD_VECTOR 1               // for the std::vector form
#include <TinyJSON.h>
#include <esp32-psram.h>

using esp32_psram::AllocatorPSRAM;               // PSRAM first, internal RAM as fallback

Array<float, AllocatorPSRAM<float> > readings(1000);
std::vector<float, AllocatorPSRAM<float> > history;   // grows in PSRAM
reader.on("readings[].t", readings);
reader.on("archive[]", history);                      // a different path: each path takes one target
```

- `AllocatorPSRAM<T>` tries PSRAM first and falls back to internal RAM. `AllocatorOnlyPSRAM<T>`
  uses PSRAM only; without PSRAM its allocation fails, and the array then has capacity 0.
- The library's allocators assert on failure (Arduino builds have exceptions off), so check
  that the board has PSRAM before relying on `AllocatorOnlyPSRAM`.
- Compile-checked with the ESP32 core for `Array` and `std::vector`. These allocators are
  ESP32-only, so they are not part of the desktop build.

### `std::vector` (desktop and 32-bit boards)

Enable it with `TinyJSON_ENABLE_STD_VECTOR` (see [Configuration](configuration.md)). The vector grows as needed:

```cpp
std::vector<float> readings;            // any allocator: std::vector<float, MyAlloc>
reader.on("readings[].t", readings);
```

- Each parse clears the vector, then appends every matching value.
- The second template parameter is an allocator: `std::vector<float, MyAllocator<float> >`.
- It allocates memory and is therefore not available on AVR by default, since that board has
  2 KB of RAM. Use `Array` there.

The following table compares the three forms:

| Form                                   | Storage         | Size limit | Heap                     | Available on AVR       |
|-----------------------------------------|-----------------|------------|--------------------------|------------------------|
| `Array<T>(buf, n)`                      | caller's buffer | `n`        | no                       | yes                    |
| `Array<T, StaticBuffer<T, N>>`          | inside the array| `N`        | no                       | yes                    |
| `Array<T, std::allocator<T>>`           | allocator       | `n`        | depends on the allocator | no (by default)        |
| `std::vector<T, A>`                     | allocator `A`   | none       | depends on the allocator | no (by default)        |
