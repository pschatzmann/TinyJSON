// NestedObjects: paths reach into nested objects and arrays. The last
// matching value is kept, so "readings[].t" leaves the last reading in t.
#include <TinyJSON.h>

const char json[] =
    "{"
    "\"device\":\"sensor1\","
    "\"network\":{\"ssid\":\"MyNetwork\",\"channel\":6},"
    "\"battery\":{\"voltage\":3.7,\"cells\":{\"count\":2}},"
    "\"readings\":[{\"t\":21.5},{\"t\":22.0}]"
    "}";

Reader reader;
int channel = 0;
float voltage = 0;
float lastReading = 0;

void setup() {
    Serial.begin(115200);
    while (!Serial) {
    }

    reader.on("network.channel", channel);
    reader.on("battery.voltage", voltage);
    reader.on("readings[].t", lastReading);

    Status status = reader.parse(json, sizeof(json) - 1);
    Serial.println(status.ok() ? "valid" : "invalid");
    Serial.println(channel);
    Serial.println(voltage);
    Serial.println(lastReading);
    exitOnDesktop();   // desktop: done; on a board: nothing
}

void loop() {}
