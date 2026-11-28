// FixedBufferWriter: serialize into a caller-owned buffer. Nothing is allocated;
// overflow is reported, never written past the buffer.
#include <TinyJSON.h>

char out[96];

void setup() {
    Serial.begin(115200);
    while (!Serial) {
    }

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

    Status status = writer.status();
    if (status.ok()) {
        Serial.write((const uint8_t*)out, sink.size());
        Serial.println();
    } else {
        Serial.print("write error ");
        Serial.print((int)status.error);
        Serial.print(" after ");
        Serial.print(status.position);
        Serial.println(" bytes");
    }
    exitOnDesktop();   // desktop: done; on a board: nothing
}

void loop() {}
