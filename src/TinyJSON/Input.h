// Input sources. A source delivers bytes one at a time.
#ifndef TINYJSON_INPUT_H
#define TINYJSON_INPUT_H

#include <stddef.h>

namespace TinyJSON {

// Return values of Source::read() besides a byte (0..255).
const int kEndOfInput = -1;  // sticky: no more data
const int kTimeout = -2;     // no data within the source's timeout; not sticky

/// @brief Byte source for Reader::parse(). Implement read() to deliver bytes.
/// read() returns a byte 0..255, kEndOfInput (-1, sticky), or kTimeout (-2, not sticky).
class Source {
public:
    virtual ~Source() {}
    virtual int read() = 0;
};

/// @brief Source over a caller-owned buffer. Reads the bytes once, from start to end.
class BufferSource : public Source {
public:
    BufferSource() : data_(0), size_(0), pos_(0) {}
    BufferSource(const char* data, size_t size) : data_(data), size_(size), pos_(0) {}

    int read() override {
        if (pos_ >= size_) return kEndOfInput;
        return static_cast<unsigned char>(data_[pos_++]);
    }

private:
    const char* data_;
    size_t size_;
    size_t pos_;
};

/// @brief Adapts any object with an `int read()` method (returning -1 at end of input).
/// Use it to parse from a stream that is not an Arduino Stream.
template <class T>
class StreamSource : public Source {
public:
    explicit StreamSource(T& stream) : stream_(stream) {}

    int read() override {
        int c = stream_.read();
        return c < 0 ? kEndOfInput : (c & 0xFF);
    }

private:
    T& stream_;
};

}  // namespace TinyJSON

#endif  // TINYJSON_INPUT_H
