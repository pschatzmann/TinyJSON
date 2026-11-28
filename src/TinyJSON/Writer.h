// Writer: incremental JSON serialization to a Sink (fixed buffer or Print).
#ifndef TINYJSON_WRITER_H
#define TINYJSON_WRITER_H

#include <stddef.h>
#include <stdint.h>

#include "Config.h"
#include "Output.h"
#include "Scanner.h"
#include "Types.h"

namespace TinyJSON {

/// @brief Writes JSON incrementally to a Sink, without building a document.
/// Object members need a key; array elements and the root value must not have one. Misuse sets
/// a sticky error reported by status(). Strings are escaped; numbers use the formats of decision D9.
// Incremental writer with a nesting limit of MaxDepth (1..200). Use Writer for the
// default (MaxDepth) or BasicWriter<4> for another depth.
template <int MaxDepth = TinyJSON_MAX_DEPTH>
class BasicWriter {
public:
    static_assert(MaxDepth >= 1 && MaxDepth <= 200, "MaxDepth must be between 1 and 200");

public:
    explicit BasicWriter(Sink& sink)
        : sink_(&sink), error_(Error::None), bytes_(0), depth_(0), rootDone_(false) {
        for (uint8_t i = 0; i < (MaxDepth + 7) / 8; ++i) {
            kind_[i] = 0;
            items_[i] = 0;
        }
    }

    // Containers. The key overloads are for members of an object; the others
    // are for array elements or the root value.
    void beginObject() { beginContainer(0, true); }
    void beginObject(const char* key) { beginContainer(key, true); }
    void endObject() { endContainer(true); }
    void beginArray() { beginContainer(0, false); }
    void beginArray(const char* key) { beginContainer(key, false); }
    void endArray() { endContainer(false); }

    void writeNull() { emitNull(0); }
    void writeNull(const char* key) { emitNull(key); }

    void write(bool v) { emitBool(0, v); }
    void write(const char* key, bool v) { emitBool(key, v); }

    void write(const char* s) { emitString(0, s); }
    void write(const char* key, const char* s) { emitString(key, s); }
    void write(StringView s) { emitView(0, s); }
    void write(const char* key, StringView s) { emitView(key, s); }

    void write(int v) { emitSigned(0, v); }
    void write(const char* key, int v) { emitSigned(key, v); }
    void write(long v) { emitSigned(0, v); }
    void write(const char* key, long v) { emitSigned(key, v); }
    void write(long long v) { emitSigned(0, v); }
    void write(const char* key, long long v) { emitSigned(key, v); }

    void write(unsigned int v) { emitUnsigned(0, v); }
    void write(const char* key, unsigned int v) { emitUnsigned(key, v); }
    void write(unsigned long v) { emitUnsigned(0, v); }
    void write(const char* key, unsigned long v) { emitUnsigned(key, v); }
    void write(unsigned long long v) { emitUnsigned(0, v); }
    void write(const char* key, unsigned long long v) { emitUnsigned(key, v); }

#if TinyJSON_ENABLE_FLOAT
    void write(double v) { emitDouble(0, v); }
    void write(const char* key, double v) { emitDouble(key, v); }
#endif

    // Status of the first error; sticky. position = bytes written when it happened.
    Status status() const { return makeStatus(error_, bytes_); }
    bool ok() const { return error_ == Error::None; }
    size_t size() const { return bytes_; }

private:
    void fail(Error e) {
        if (error_ == Error::None) error_ = e;
    }

    void out(const char* data, size_t n) {
        if (error_ != Error::None || n == 0) return;
        Error e = sink_->write(data, n);
        if (e != Error::None) {
            fail(e);
            return;
        }
        bytes_ += n;
    }

    void out(char c) { out(&c, 1); }

    bool isObject(uint8_t level) const { return ((kind_[level / 8] >> (level % 8)) & 1u) != 0; }
    bool hasItems(uint8_t level) const { return ((items_[level / 8] >> (level % 8)) & 1u) != 0; }

    static void setBit(uint8_t* bits, uint8_t level, bool value) {
        uint8_t mask = static_cast<uint8_t>(1u << (level % 8));
        if (value) {
            bits[level / 8] |= mask;
        } else {
            bits[level / 8] &= static_cast<uint8_t>(~mask);
        }
    }

    // Writes the separator and key for the next value; checks the call sequence.
    Error beginValue(const char* key) {
        if (depth_ == 0) {
            if (key != 0 || rootDone_) return Error::InvalidState;
            rootDone_ = true;
            return Error::None;
        }
        bool object = isObject(static_cast<uint8_t>(depth_ - 1));
        if (object != (key != 0)) return Error::InvalidState;
        uint8_t level = static_cast<uint8_t>(depth_ - 1);
        if (hasItems(level)) out(',');
        setBit(items_, level, true);
        if (key != 0) {
            writeEscaped(key, strlenOf(key));
            out(':');
        }
        return Error::None;
    }

    static size_t strlenOf(const char* s) {
        size_t n = 0;
        while (s[n] != 0) ++n;
        return n;
    }

    void beginContainer(const char* key, bool object) {
        if (!ok()) return;
        if (depth_ >= MaxDepth) {
            fail(Error::NestingTooDeep);
            return;
        }
        Error e = beginValue(key);
        if (e != Error::None) {
            fail(e);
            return;
        }
        out(object ? '{' : '[');
        uint8_t level = depth_;
        setBit(kind_, level, object);
        setBit(items_, level, false);
        ++depth_;
    }

    void endContainer(bool object) {
        if (!ok()) return;
        if (depth_ == 0 || isObject(static_cast<uint8_t>(depth_ - 1)) != object) {
            fail(Error::InvalidState);
            return;
        }
        out(object ? '}' : ']');
        --depth_;
    }

    static const char* hexDigits() { return "0123456789abcdef"; }

    // Writes a JSON string literal with escapes (decision D10).
    void writeEscaped(const char* s, size_t n) {
        if (!ok()) return;
        out('"');
        detail::Utf8State utf8;
        size_t run = 0;
        for (size_t i = 0; i < n && ok(); ++i) {
            unsigned char c = static_cast<unsigned char>(s[i]);
            if (c >= 0x80) {
                if (TinyJSON_STRICT_UTF8 && !utf8.feed(c)) {
                    fail(Error::InvalidUtf8);
                    return;
                }
                continue;
            }
            if (TinyJSON_STRICT_UTF8 && !utf8.complete()) {
                fail(Error::InvalidUtf8);
                return;
            }
            char esc[6];
            size_t len = 0;
            switch (c) {
                case '"': esc[0] = '\\'; esc[1] = '"'; len = 2; break;
                case '\\': esc[0] = '\\'; esc[1] = '\\'; len = 2; break;
                case '\b': esc[0] = '\\'; esc[1] = 'b'; len = 2; break;
                case '\f': esc[0] = '\\'; esc[1] = 'f'; len = 2; break;
                case '\n': esc[0] = '\\'; esc[1] = 'n'; len = 2; break;
                case '\r': esc[0] = '\\'; esc[1] = 'r'; len = 2; break;
                case '\t': esc[0] = '\\'; esc[1] = 't'; len = 2; break;
                default:
                    if (c < 0x20) {
                        esc[0] = '\\';
                        esc[1] = 'u';
                        esc[2] = '0';
                        esc[3] = '0';
                        esc[4] = hexDigits()[c >> 4];
                        esc[5] = hexDigits()[c & 0xF];
                        len = 6;
                    }
                    break;
            }
            if (len == 0) continue;
            out(s + run, i - run);
            out(esc, len);
            run = i + 1;
        }
        if (ok()) {
            if (TinyJSON_STRICT_UTF8 && !utf8.complete()) {
                fail(Error::InvalidUtf8);
                return;
            }
            out(s + run, n - run);
            out('"');
        }
    }

    void emitNull(const char* key) {
        if (!ok()) return;
        Error e = beginValue(key);
        if (e != Error::None) return fail(e);
        out("null", 4);
    }

    void emitBool(const char* key, bool v) {
        if (!ok()) return;
        Error e = beginValue(key);
        if (e != Error::None) return fail(e);
        if (v) {
            out("true", 4);
        } else {
            out("false", 5);
        }
    }

    void emitString(const char* key, const char* s) {
        if (!ok()) return;
        if (s == 0) {
            emitNull(key);
            return;
        }
        Error e = beginValue(key);
        if (e != Error::None) return fail(e);
        writeEscaped(s, strlenOf(s));
    }

    void emitView(const char* key, StringView s) {
        if (!ok()) return;
        Error e = beginValue(key);
        if (e != Error::None) return fail(e);
        writeEscaped(s.data, s.size);
    }

    void emitMagnitude(const char* key, bool negative, uint64_t magnitude) {
        if (!ok()) return;
        char digits[24];
        size_t n = 0;
        do {
            digits[n++] = static_cast<char>('0' + magnitude % 10);
            magnitude /= 10;
        } while (magnitude != 0);
        char buf[25];
        size_t len = 0;
        if (negative) buf[len++] = '-';
        while (n > 0) buf[len++] = digits[--n];
        Error e = beginValue(key);
        if (e != Error::None) return fail(e);
        out(buf, len);
    }

    void emitSigned(const char* key, long long v) {
        if (v < 0) {
            emitMagnitude(key, true, static_cast<uint64_t>(-(v + 1)) + 1u);
        } else {
            emitMagnitude(key, false, static_cast<uint64_t>(v));
        }
    }

    void emitUnsigned(const char* key, unsigned long long v) {
        emitMagnitude(key, false, static_cast<uint64_t>(v));
    }

#if TinyJSON_ENABLE_FLOAT
    // Fixed notation with up to 6 fractional digits, exponent form for |v| < 1e-6
    // or |v| >= 1e12 (decision D9).
    void emitDouble(const char* key, double v) {
        if (!ok()) return;
        if (v != v || v - v != 0.0) {  // NaN or infinity
            fail(Error::InvalidNumber);
            return;
        }
        Error e = beginValue(key);
        if (e != Error::None) return fail(e);
        char buf[40];
        size_t n = 0;
        if (v < 0) {
            buf[n++] = '-';
            v = -v;
        }
        if (v == 0) {
            buf[n++] = '0';
        } else if (v >= 1e12 || v < 1e-6) {
            int exp = 0;
            while (v >= 10.0) {
                v /= 10.0;
                ++exp;
            }
            while (v < 1.0) {
                v *= 10.0;
                --exp;
            }
            uint64_t m = static_cast<uint64_t>(v * 1000000.0 + 0.5);
            if (m >= 10000000u) {
                m = 1000000u;
                ++exp;
            }
            n += writeDigits(buf + n, m / 1000000u, false);
            n += writeFraction(buf + n, m % 1000000u);
            buf[n++] = 'e';
            buf[n++] = exp < 0 ? '-' : '+';
            n += writeDigits(buf + n, static_cast<uint64_t>(exp < 0 ? -exp : exp), false);
        } else {
            uint64_t m = static_cast<uint64_t>(v * 1000000.0 + 0.5);
            n += writeDigits(buf + n, m / 1000000u, false);
            n += writeFraction(buf + n, m % 1000000u);
        }
        out(buf, n);
    }

    static size_t writeDigits(char* buf, uint64_t value, bool) {
        char tmp[24];
        size_t k = 0;
        do {
            tmp[k++] = static_cast<char>('0' + value % 10);
            value /= 10;
        } while (value != 0);
        size_t n = 0;
        while (k > 0) buf[n++] = tmp[--k];
        return n;
    }

    // Writes ".ddddd" with trailing zeros removed; nothing if the fraction is zero.
    static size_t writeFraction(char* buf, uint64_t fraction) {
        if (fraction == 0) return 0;
        char digits[6];
        for (int i = 5; i >= 0; --i) {
            digits[i] = static_cast<char>('0' + fraction % 10);
            fraction /= 10;
        }
        int last = 5;
        while (last > 0 && digits[last] == '0') --last;
        size_t n = 0;
        buf[n++] = '.';
        for (int i = 0; i <= last; ++i) buf[n++] = digits[i];
        return n;
    }
#endif

    Sink* sink_;
    Error error_;
    size_t bytes_;
    uint8_t depth_;
    bool rootDone_;
    uint8_t kind_[(MaxDepth + 7u) / 8u];
    uint8_t items_[(MaxDepth + 7u) / 8u];
};

// Default writer: nesting limited by TinyJSON_MAX_DEPTH.
typedef BasicWriter<> Writer;

}  // namespace TinyJSON

#endif  // TINYJSON_WRITER_H
