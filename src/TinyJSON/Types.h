// Common types: token types, error codes, status and string views.
#ifndef TINYJSON_TYPES_H
#define TINYJSON_TYPES_H

#include <stddef.h>
#include <stdint.h>

#include "Config.h"

namespace TinyJSON {

enum class Type : uint8_t {
    ObjectStart,
    ObjectEnd,
    ArrayStart,
    ArrayEnd,
    String,
    Number,
    Boolean,
    Null
};

enum class Error : uint8_t {
    None,
    UnexpectedCharacter,
    UnexpectedEnd,
    InvalidNumber,
    InvalidEscape,
    InvalidUnicode,
    InvalidUtf8,
    NestingTooDeep,
    BufferTooSmall,
    TypeMismatch,
    OutOfRange,
    MissingValue,
    TrailingData,
    OutputError,
    InvalidState,
    Aborted,  // a handler returned false
    Timeout   // the source had no data in time (see Reader::resume)
};

/// @brief Result of a parse or write: an Error and the byte position where it happened.
/// Check ok() first; position is meaningful only when the error is not None.
struct Status {
    Error error;
    size_t position;

    bool ok() const { return error == Error::None; }
};

inline Status makeStatus(Error error, size_t position) {
    Status s = {error, position};
    return s;
}

/// @brief Non-owning view of bytes (data and size).
/// For JSON strings the bytes are the raw source text: quotes excluded, escapes not decoded.
struct StringView {
    const char* data;
    size_t size;

    bool empty() const { return size == 0; }

    // True if the view holds exactly the bytes of the NUL-terminated text.
    bool equals(const char* text) const {
        size_t i = 0;
        for (; i < size; ++i) {
            if (text[i] == 0 || data[i] != text[i]) return false;
        }
        return text[size] == 0;
    }
};

}  // namespace TinyJSON

#endif  // TINYJSON_TYPES_H
