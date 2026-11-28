// Arduino adapters. Included by TinyJSON.h when ARDUINO is defined.
#ifndef TINYJSON_ARDUINO_H
#define TINYJSON_ARDUINO_H

#include <Arduino.h>

#include "Input.h"
#include "Output.h"

namespace TinyJSON {

/// @brief Source over an Arduino Stream (Serial, WiFiClient, ...).
/// A missing byte is reported as kTimeout, so the parser can suspend and resume().
class ArduinoSource : public Source {
public:
    explicit ArduinoSource(Stream& stream) : stream_(stream) {}

    int read() override {
        int c = stream_.read();
        return c < 0 ? kTimeout : (c & 0xFF);
    }

private:
    Stream& stream_;
};

/// @brief Sink over an Arduino Print (Serial, WiFiClient, ...).
class PrintSink : public Sink {
public:
    explicit PrintSink(Print& print) : print_(print) {}

    Error write(const char* data, size_t length) override {
        size_t n = print_.write(reinterpret_cast<const uint8_t*>(data), length);
        return n == length ? Error::None : Error::OutputError;
    }

private:
    Print& print_;
};

}  // namespace TinyJSON

#endif  // TINYJSON_ARDUINO_H
