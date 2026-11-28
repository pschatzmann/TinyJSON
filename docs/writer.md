# Writer

`Writer` writes JSON directly to a sink, without building a document in memory. Use
`BufferSink` for a fixed buffer, or `PrintSink` to write to an Arduino `Print` such as `Serial`.

```cpp
char out[96];
BufferSink sink(out, sizeof(out));
Writer writer(sink);

writer.beginObject();
writer.write("device", "sensor1");
writer.write("temperature", 21.5);
writer.beginArray("values");
writer.write(10);
writer.write(20);
writer.endArray();
writer.endObject();

if (writer.ok()) {
    // sink.size() bytes of JSON are in out
}
```

To write to a `Print`:

```cpp
PrintSink printSink(Serial);
Writer writer(printSink);
writer.beginObject();
writer.write("ok", true);
writer.endObject();
```

## Rules

- Object members need a key: `write("key", value)`, `beginObject("key")`, `beginArray("key")`.
- Array elements and the root value must not have a key.
- A second root value is an error (`InvalidState`).
- `endObject()` must close an object and `endArray()` an array, otherwise `InvalidState`.
- `NaN` and infinity are not JSON: writing them sets `InvalidNumber`.
- Errors are sticky. The first error is kept, later calls do nothing, and `status()` reports
  the error and the byte count when it happened.

## Values

- Strings are escaped: a double quote, a backslash, control characters, with `\uXXXX` for the rest. Valid UTF-8 is
  written unchanged; with `TinyJSON_STRICT_UTF8` invalid UTF-8 gives `InvalidUtf8`.
- Integers are written in full (`int`, `long`, `long long` and their unsigned forms).
- Floating point values are written with at most 6 decimal places; very small or very large
  magnitudes use exponent notation (`1e-7`, `1e+15`). Precision beyond 6 decimals is not kept.
- `write(nullptr)` writes `null`; `writeNull()` writes it explicitly.

## Nesting depth

Like `Reader`, `Writer` allows `TinyJSON_MAX_DEPTH` levels by default. For another depth use
the template `BasicWriter`, with the depth as its argument:

```cpp
BasicWriter<4> writer(sink);   // up to 4 levels
```

A deeper nesting ends with `NestingTooDeep`.

See [Errors](errors.md) for the error codes and [Memory](memory.md) for the size of a writer.
