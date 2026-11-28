// Output sinks. A sink receives bytes from the writer.
#ifndef TINYJSON_OUTPUT_H
#define TINYJSON_OUTPUT_H

#include <stddef.h>

#include "Types.h"

namespace TinyJSON {

/// @brief Destination for the Writer. Implement write() to accept bytes; return an Error on failure.
class Sink {
public:
    virtual ~Sink() {}
    virtual Error write(const char* data, size_t length) = 0;
};

/// @brief Sink over a caller-owned fixed buffer. Writing past the end fails with BufferTooSmall;
/// the buffer is never overrun.
class BufferSink : public Sink {
public:
    BufferSink() : buf_(0), cap_(0), len_(0) {}
    BufferSink(char* buf, size_t cap) : buf_(buf), cap_(cap), len_(0) {}

    Error write(const char* data, size_t length) override {
        if (length > cap_ - len_) return Error::BufferTooSmall;
        for (size_t i = 0; i < length; ++i) buf_[len_++] = data[i];
        return Error::None;
    }

    size_t size() const { return len_; }
    const char* data() const { return buf_; }
    void reset() { len_ = 0; }

private:
    char* buf_;
    size_t cap_;
    size_t len_;
};

}  // namespace TinyJSON

#endif  // TINYJSON_OUTPUT_H
