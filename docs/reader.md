# Reader

### Paths

Each registration names a path into the document:

| Path              | Matches                                          |
|-------------------|--------------------------------------------------|
| `device`          | member `device` of the root object               |
| `battery.voltage` | nested member                                    |
| `values[0]`       | element 0 of array `values`                      |
| `readings[].t`    | member `t` of every element of `readings`        |
| `""`              | the root value                                   |

Path syntax: object keys are separated by `.`; `[n]` is an exact index, `[]` any index.
Keys containing `.`, `[`, `]` or a backslash cannot be addressed.

### Typed targets

Pass a variable and the value is stored in it when the path matches:

| Target                          | Receives                                                  |
|---------------------------------|-----------------------------------------------------------|
| `float`, `double`               | a number                                                  |
| `int`, `long`, `int32_t`, ...   | an integer (no fraction or exponent)                      |
| `String`, `std::string`*        | a string of any length; the whole text is kept            |
| `Array<E, Alloc>`               | every matching value, up to its capacity (see [Arrays](arrays.md))     |
| `std::vector<E, A>`*            | every matching value, appended; cleared at each `parse()` |

\* `std::string` and `std::vector` need `TinyJSON_ENABLE_STD_STRING` and
`TinyJSON_ENABLE_STD_VECTOR` (see [Configuration](configuration.md)). They allocate memory, as does an
`Array` with a heap allocator.

- Floating point: `float` results were bit-exact against correctly rounded values on 20,000
  random decimals. `double` results can differ from the correctly rounded value by a few units
  in the last place, so compare doubles with a tolerance.
- A path takes one target or handler. A second registration on the same path fails with `InvalidState`.
- A variable that matches several times keeps the **last** value (a vector keeps all).
- A value of the wrong kind or out of range **ends the parse** with `TypeMismatch` or
  `OutOfRange` at that byte. The variable keeps the values stored before the error.

### Handlers

When you need the value's type or more than one conversion, pass a callable. It is
stored by reference, so pass a named variable (a temporary does not compile):

```cpp
auto onSensor = [](const Value& v) {
    if (v.type() == Type::String) { /* ... */ }
};
reader.on("sensor", onSensor);
```

- A handler takes `const Value&` and returns `void` or `bool`. Returning `false` stops
  the parse with `Error::Aborted`.
- `Value`: `type()`, `as(T&)`, `read(T&)` (returns the `Error`), `string()`,
  `decode(buf, cap)`, `decodedSize()`.
- A container path fires with `ObjectStart`/`ArrayStart` before its children, and with
  `ObjectEnd`/`ArrayEnd` after them.
- `onString(path, handler)` delivers a string as decoded chunks
  `handler(StringView chunk, bool last)` of at most `TinyJSON_CHUNK_LENGTH` bytes. A
  multi-byte UTF-8 character can span two chunks.
- A handler on a value longer than `TinyJSON_MAX_VALUE_LENGTH` fails with `BufferTooSmall`;
  use a `String` target or `onString` for long text.

### Nesting depth

`Reader` and `Writer` allow `TinyJSON_MAX_DEPTH` levels (default 8). A different depth is a
template parameter, and it sizes the reader's or writer's tables, so a deeper reader uses more
memory:

```cpp
BasicReader<16> reader;   // up to 16 levels
BasicWriter<4> writer(sink);
```

`Reader` and `Writer` are the default depth. A deeper document than the reader allows ends
the parse with `NestingTooDeep`.

### Parsing and validation

- `parse(json, length)` and `parse(source)` start a new document.
- `resume()` continues after `Error::Timeout`, from the byte where it stopped (see [Streams](streams.md)).
- `Reader::validate(json, length)` checks a buffer and calls no handler.
- Callbacks that already ran are not undone when an error occurs.
