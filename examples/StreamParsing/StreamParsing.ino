// StreamParsing: print values from JSON arriving on Serial, one byte at a time.
// The document is endless, so the handler prints each value as it arrives. A
// timeout suspends the parser; resume() continues from the same byte.
#include <TinyJSON.h>

ArduinoSource source(Serial);
Reader reader;

auto onValue = [](const Value& v) {
    float value = 0;
    if (v.as(value)) Serial.println(value);
};

void setup() {
    Serial.begin(115200);
    reader.on("sensor.value", onValue);
}

void loop() {
    static bool started = false;
    Status status = started ? reader.resume() : reader.parse(source);
    started = true;
    if (status.ok()) {                            // the document ended normally
        Serial.println("document complete");
        started = false;
    } else if (status.error != Error::Timeout) {  // a real error: report and start over
        Serial.print("stopped: error ");
        Serial.println((int)status.error);
        started = false;
    }
    exitOnDesktop();   // desktop: the input is used up (end of input reads as a timeout)
}
