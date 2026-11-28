// BasicParsing: fill variables directly from a JSON buffer, including an array.
#include <TinyJSON.h>

const char json[] =
    "{\"device\":\"sensor1\",\"temperature\":21.5,\"humidity\":62,"
    "\"readings\":[20.1,21.5,22.0]}";

String device;
float temperature = 0;
int humidity = 0;

float readingStorage[4];
Array<float> readings(readingStorage, 4);   // room for 4 values; size() counts the stored ones

Reader reader;

void setup() {
    Serial.begin(115200);
    while (!Serial) {
    }

    reader.on("device", device);
    reader.on("temperature", temperature);
    reader.on("humidity", humidity);
    reader.on("readings[]", readings);

    Status status = reader.parse(json, sizeof(json) - 1);
    if (!status.ok()) {
        Serial.print("parse error ");
        Serial.print((int)status.error);
        Serial.print(" at byte ");
        Serial.println(status.position);
        return;
    }
    Serial.println(device);
    Serial.println(temperature);
    Serial.println(humidity);
    for (size_t i = 0; i < readings.size(); ++i) {
        Serial.println(readings[i]);
    }
    exitOnDesktop();   // desktop: done; on a board: nothing
}

void loop() {}
