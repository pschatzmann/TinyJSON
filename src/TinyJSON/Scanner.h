// Lexical helpers: byte cursor, UTF-8 validation, incremental escape decoder.
// The token state machines live in Reader (they must be resumable). Internal.
#ifndef TINYJSON_SCANNER_H
#define TINYJSON_SCANNER_H

#include <stddef.h>
#include <stdint.h>

#include "Config.h"
#include "Input.h"
#include "Types.h"

namespace TinyJSON {
namespace detail {

const int kNoLookahead = -3;

inline Error eofError(int ch) { return ch == kTimeout ? Error::Timeout : Error::UnexpectedEnd; }

// Byte cursor with one byte of look-ahead. `pos` counts consumed bytes.
struct Cursor {
    Source* source;
    int la;
    size_t pos;

    Cursor() : source(0), la(kNoLookahead), pos(0) {}

    void reset(Source* s) {
        source = s;
        la = kNoLookahead;
        pos = 0;
    }

    // Returns the next byte, kEndOfInput (sticky) or kTimeout (not stored).
    int peek() {
        if (la == kNoLookahead) {
            int c = source->read();
            if (c == kTimeout) return kTimeout;
            la = c;
        }
        return la;
    }

    int get() {
        int c = peek();
        if (c >= 0) {
            la = kNoLookahead;
            ++pos;
        }
        return c;
    }
};

inline bool isDigit(int c) { return c >= '0' && c <= '9'; }

inline int hexValue(int c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Skips whitespace and returns the next byte (or kEndOfInput / kTimeout).
// Callers must use this value: a second peek() could read the source again.
inline int skipWhitespace(Cursor& c) {
    for (;;) {
        int ch = c.peek();
        if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') {
            c.get();
        } else {
            return ch;
        }
    }
}

// Strict UTF-8 validation (RFC 3629), one byte at a time.
struct Utf8State {
    uint8_t need;
    uint8_t lo;
    uint8_t hi;

    Utf8State() : need(0), lo(0x80), hi(0xBF) {}

    bool feed(uint8_t b) {
        if (need == 0) {
            if (b < 0x80) return true;
            lo = 0x80;
            hi = 0xBF;
            if (b >= 0xC2 && b <= 0xDF) {
                need = 1;
            } else if (b >= 0xE0 && b <= 0xEF) {
                need = 2;
                if (b == 0xE0) lo = 0xA0;
                if (b == 0xED) hi = 0x9F;
            } else if (b >= 0xF0 && b <= 0xF4) {
                need = 3;
                if (b == 0xF0) lo = 0x90;
                if (b == 0xF4) hi = 0x8F;
            } else {
                return false;
            }
            return true;
        }
        if (b < lo || b > hi) return false;
        --need;
        lo = 0x80;
        hi = 0xBF;
        return true;
    }

    bool complete() const { return need == 0; }
};

// ---------------------------------------------------------------------------
// Incremental escape decoder: raw bytes in, decoded UTF-8 bytes out.
// Raw bytes must already be validated by the scanners above.
// ---------------------------------------------------------------------------
inline size_t encodeUtf8(uint32_t cp, char* out) {
    if (cp < 0x80) {
        out[0] = static_cast<char>(cp);
        return 1;
    }
    if (cp < 0x800) {
        out[0] = static_cast<char>(0xC0 | (cp >> 6));
        out[1] = static_cast<char>(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp < 0x10000) {
        out[0] = static_cast<char>(0xE0 | (cp >> 12));
        out[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out[2] = static_cast<char>(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = static_cast<char>(0xF0 | (cp >> 18));
    out[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
    out[2] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
    out[3] = static_cast<char>(0x80 | (cp & 0x3F));
    return 4;
}

class IncDecoder {
public:
    IncDecoder() : state_(0), hex_(0), cp_(0), hi_(0) {}

    // Feeds one raw byte; writes 0..4 decoded bytes to out and returns their count.
    size_t feed(char raw, char* out) {
        unsigned char c = static_cast<unsigned char>(raw);
        switch (state_) {
            case 0:
                if (c != '\\') {
                    out[0] = raw;
                    return 1;
                }
                state_ = 1;
                return 0;
            case 1:
                state_ = 0;
                switch (c) {
                    case '"': case '\\': case '/': out[0] = raw; return 1;
                    case 'b': out[0] = '\b'; return 1;
                    case 'f': out[0] = '\f'; return 1;
                    case 'n': out[0] = '\n'; return 1;
                    case 'r': out[0] = '\r'; return 1;
                    case 't': out[0] = '\t'; return 1;
                    case 'u': state_ = 2; hex_ = 0; cp_ = 0; return 0;
                    default: return 0;
                }
            case 2:
            case 5:
                cp_ = cp_ * 16 + static_cast<uint32_t>(hexValue(c));
                if (++hex_ < 4) return 0;
                if (state_ == 2) {
                    if (cp_ >= 0xD800 && cp_ <= 0xDBFF) {
                        hi_ = cp_;
                        state_ = 3;
                        return 0;
                    }
                    state_ = 0;
                    return encodeUtf8(cp_, out);
                }
                state_ = 0;
                return encodeUtf8(0x10000 + ((hi_ - 0xD800) << 10) + (cp_ - 0xDC00), out);
            case 3:
                if (c == '\\') state_ = 4;
                return 0;
            case 4:
                if (c == 'u') {
                    state_ = 5;
                    hex_ = 0;
                    cp_ = 0;
                }
                return 0;
            default:
                return 0;
        }
    }

private:
    uint8_t state_;
    uint8_t hex_;
    uint32_t cp_;
    uint32_t hi_;
};

// Decodes raw string content into buf (NUL-terminated). BufferTooSmall if the
// decoded text plus terminator does not fit; buf then holds a prefix.
inline Status decodeString(StringView raw, char* buf, size_t cap) {
    if (cap == 0 || buf == 0) return makeStatus(Error::BufferTooSmall, 0);
    IncDecoder dec;
    char tmp[4];
    size_t total = 0;
    for (size_t i = 0; i < raw.size; ++i) {
        size_t n = dec.feed(raw.data[i], tmp);
        for (size_t j = 0; j < n; ++j) {
            if (total + 1 < cap) buf[total] = tmp[j];
            ++total;
        }
    }
    if (total + 1 > cap) {
        buf[cap - 1] = 0;
        return makeStatus(Error::BufferTooSmall, 0);
    }
    buf[total] = 0;
    return makeStatus(Error::None, 0);
}

inline size_t decodedLength(StringView raw) {
    IncDecoder dec;
    char tmp[4];
    size_t total = 0;
    for (size_t i = 0; i < raw.size; ++i) total += dec.feed(raw.data[i], tmp);
    return total;
}

}  // namespace detail
}  // namespace TinyJSON

#endif  // TINYJSON_SCANNER_H
