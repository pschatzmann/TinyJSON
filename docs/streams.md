# Streams and endless documents

A stream can deliver a document slowly, or never end. When `parse(source)` reads a byte
and the source has nothing yet, it returns `Error::Timeout`. The parser keeps its state,
so `resume()` continues from the same byte:

```cpp
Status status = reader.parse(source);            // starts the document
while (status.error == Error::Timeout) {
    status = reader.resume();                    // continues from the same byte
}
```

Rules:

- Call `resume()` only after a `Timeout`. Otherwise it returns `InvalidState`.
- `parse()` starts a new document; `resume()` continues the current one.
- A timeout can happen at any byte, including inside a string, a number or a literal.
- A parse ends where its top-level value ends. If more data follows in the same stream, that
  parse returns `TrailingData` at the next byte. Calling `parse(source)` again reads the next
  document; the byte that was looked at is not lost. Use this for streams of documents.
- Values already delivered to a handler or target are not delivered again.
- A value is delivered when its last byte is known. A number is complete only when the
  byte after it arrives, so it is delivered one byte late.

### Endless document on `Serial`

For a document that never ends, call `resume()` once per `loop()` iteration rather than
in a `while` loop, so the sketch stays responsive:

```cpp
#include <TinyJSON.h>

ArduinoSource source(Serial);
Reader reader;
float temperature = 0;
bool started = false;

void setup() {
    Serial.begin(115200);
    Serial.setTimeout(10);                          // a quiet line times out after 10 ms
    reader.on("sensor.temperature", temperature);
}

void loop() {
    Status status = started ? reader.resume() : reader.parse(source);
    started = true;
    if (status.error == Error::Timeout) return;     // normal: no byte has arrived yet

    // An endless document never ends: reaching here means an error or an early end.
    Serial.print("stopped: error ");
    Serial.print((int)status.error);
    Serial.print(" at byte ");
    Serial.println(status.position);
    started = false;                                // the next loop() starts a new parse
}
```

Set a short stream timeout with `Serial.setTimeout()`. Arduino's `Stream::read()` waits
up to that long for each missing byte, so the default of 1 s would stall `loop()`.
