// Conversion of raw JSON scalar text to C++ types (see Specification D7).
#ifndef TINYJSON_CONVERT_H
#define TINYJSON_CONVERT_H

#include <stddef.h>
#include <stdint.h>

#include "Config.h"
#include "Types.h"

namespace TinyJSON {
namespace detail {

// Reads "-?digits" into a magnitude. Fraction/exponent syntax -> TypeMismatch.
inline Error parseMagnitude(StringView s, bool& negative, uint64_t& magnitude) {
    negative = false;
    magnitude = 0;
    size_t i = 0;
    if (s.size == 0) return Error::InvalidNumber;
    if (s.data[0] == '-') {
        negative = true;
        i = 1;
    }
    if (i >= s.size) return Error::InvalidNumber;
    for (; i < s.size; ++i) {
        char c = s.data[i];
        if (c < '0' || c > '9') return Error::TypeMismatch;
        uint64_t d = static_cast<uint64_t>(c - '0');
        if (magnitude > (UINT64_MAX - d) / 10) return Error::OutOfRange;
        magnitude = magnitude * 10 + d;
    }
    return Error::None;
}

inline Error toInt64(Type type, StringView raw, int64_t& out) {
    if (type != Type::Number) return Error::TypeMismatch;
    bool negative = false;
    uint64_t mag = 0;
    Error e = parseMagnitude(raw, negative, mag);
    if (e != Error::None) return e;
    const uint64_t limit = static_cast<uint64_t>(INT64_MAX);
    if (!negative) {
        if (mag > limit) return Error::OutOfRange;
        out = static_cast<int64_t>(mag);
    } else {
        if (mag > limit + 1) return Error::OutOfRange;
        out = (mag == limit + 1) ? INT64_MIN : -static_cast<int64_t>(mag);
    }
    return Error::None;
}

inline Error toUInt64(Type type, StringView raw, uint64_t& out) {
    if (type != Type::Number) return Error::TypeMismatch;
    bool negative = false;
    uint64_t mag = 0;
    Error e = parseMagnitude(raw, negative, mag);
    if (e != Error::None) return e;
    if (negative && mag != 0) return Error::OutOfRange;
    out = mag;
    return Error::None;
}

#if TinyJSON_ENABLE_FLOAT
// Computes mantissa * 10^exponent in double precision (not guaranteed to be
// correctly rounded). Returns OutOfRange if the result exceeds the double range.
inline Error toDouble(Type type, StringView s, double& out) {
    if (type != Type::Number) return Error::TypeMismatch;
    size_t i = 0;
    bool negative = false;
    if (i < s.size && s.data[i] == '-') {
        negative = true;
        ++i;
    }
    uint64_t mantissa = 0;
    int digits = 0;
    int exp10 = 0;
    bool fraction = false;
    for (; i < s.size; ++i) {
        char c = s.data[i];
        if (c == '.') {
            fraction = true;
            continue;
        }
        if (c == 'e' || c == 'E') break;
        int d = c - '0';
        if (mantissa == 0 && d == 0) {
            if (fraction) --exp10;
            continue;
        }
        if (digits < 19) {
            mantissa = mantissa * 10 + static_cast<uint64_t>(d);
            ++digits;
            if (fraction) --exp10;
        } else if (!fraction) {
            ++exp10;
        }
    }
    if (i < s.size) {  // exponent part
        ++i;
        bool expNegative = false;
        if (i < s.size && (s.data[i] == '+' || s.data[i] == '-')) {
            expNegative = (s.data[i] == '-');
            ++i;
        }
        int ex = 0;
        for (; i < s.size; ++i) {
            // Stop growing past 1000: the result is out of range long before that,
            // and the value stays inside 16-bit int (AVR).
            if (ex < 1000) ex = ex * 10 + (s.data[i] - '0');
        }
        exp10 += expNegative ? -ex : ex;
    }
    double value = 0.0;
    if (mantissa != 0) {
        if (exp10 > 400) return Error::OutOfRange;
        if (exp10 < -400) {
            value = 0.0;
        } else {
            double p = 1.0;
            double base = 10.0;
            unsigned n = static_cast<unsigned>(exp10 < 0 ? -exp10 : exp10);
            while (n) {
                if (n & 1) p *= base;
                base *= base;
                n >>= 1;
            }
            value = static_cast<double>(mantissa);
            value = (exp10 < 0) ? value / p : value * p;
            // Overflow to infinity (inf - inf is NaN); works where double == float (AVR).
            if (value - value != 0.0) return Error::OutOfRange;
        }
    }
    out = negative ? -value : value;
    return Error::None;
}
#endif

}  // namespace detail

// ---------------------------------------------------------------------------
// Public conversions. Each returns Error::None on success.
// ---------------------------------------------------------------------------
inline Error convertValue(Type type, StringView raw, bool& out) {
    if (type != Type::Boolean) return Error::TypeMismatch;
    if (raw.size == 4 && raw.equals("true")) {
        out = true;
        return Error::None;
    }
    if (raw.size == 5 && raw.equals("false")) {
        out = false;
        return Error::None;
    }
    return Error::TypeMismatch;
}

inline Error convertValue(Type type, StringView raw, int32_t& out) {
    int64_t v = 0;
    Error e = detail::toInt64(type, raw, v);
    if (e != Error::None) return e;
    if (v < INT32_MIN || v > INT32_MAX) return Error::OutOfRange;
    out = static_cast<int32_t>(v);
    return Error::None;
}

inline Error convertValue(Type type, StringView raw, int64_t& out) {
    return detail::toInt64(type, raw, out);
}

// int16_t is the platform int on 8/16-bit targets (AVR), so typed targets of
// type int need these.
inline Error convertValue(Type type, StringView raw, int16_t& out) {
    int64_t v = 0;
    Error e = detail::toInt64(type, raw, v);
    if (e != Error::None) return e;
    if (v < INT16_MIN || v > INT16_MAX) return Error::OutOfRange;
    out = static_cast<int16_t>(v);
    return Error::None;
}

inline Error convertValue(Type type, StringView raw, uint16_t& out) {
    uint64_t v = 0;
    Error e = detail::toUInt64(type, raw, v);
    if (e != Error::None) return e;
    if (v > UINT16_MAX) return Error::OutOfRange;
    out = static_cast<uint16_t>(v);
    return Error::None;
}

inline Error convertValue(Type type, StringView raw, uint32_t& out) {
    uint64_t v = 0;
    Error e = detail::toUInt64(type, raw, v);
    if (e != Error::None) return e;
    if (v > UINT32_MAX) return Error::OutOfRange;
    out = static_cast<uint32_t>(v);
    return Error::None;
}

inline Error convertValue(Type type, StringView raw, uint64_t& out) {
    return detail::toUInt64(type, raw, out);
}

#if TinyJSON_ENABLE_FLOAT
inline Error convertValue(Type type, StringView raw, double& out) {
    return detail::toDouble(type, raw, out);
}

inline Error convertValue(Type type, StringView raw, float& out) {
    double v = 0.0;
    Error e = detail::toDouble(type, raw, v);
    if (e != Error::None) return e;
    if (v > 3.4028234663852886e38 || v < -3.4028234663852886e38) return Error::OutOfRange;
    out = static_cast<float>(v);
    return Error::None;
}
#endif

namespace detail {

// Any integer type, by its size and signedness. Works for every platform's int,
// long and long long without listing them (int is 32-bit on ESP32, 16-bit on AVR).
template <typename T>
Error convertIntegral(Type type, StringView raw, T& out) {
    const bool isSigned = static_cast<T>(-1) < static_cast<T>(0);
    if (isSigned) {
        int64_t v = 0;
        Error e = toInt64(type, raw, v);
        if (e != Error::None) return e;
        const int bits = 8 * static_cast<int>(sizeof(T)) - 1;
        const int64_t maxValue = bits >= 63 ? INT64_MAX : (static_cast<int64_t>(1) << bits) - 1;
        if (v > maxValue || v < -maxValue - 1) return Error::OutOfRange;
        out = static_cast<T>(v);
        return Error::None;
    }
    uint64_t v = 0;
    Error e = toUInt64(type, raw, v);
    if (e != Error::None) return e;
    const int bits = 8 * static_cast<int>(sizeof(T));
    const uint64_t maxValue = bits >= 64 ? UINT64_MAX : (static_cast<uint64_t>(1) << bits) - 1;
    if (v > maxValue) return Error::OutOfRange;
    out = static_cast<T>(v);
    return Error::None;
}

// Dispatch for Value::read: integers by size, bool and floating point explicitly.
template <typename T>
struct ReadValue {
    static Error apply(Type type, StringView raw, T& out) { return convertIntegral(type, raw, out); }
};

template <>
struct ReadValue<bool> {
    static Error apply(Type type, StringView raw, bool& out) { return convertValue(type, raw, out); }
};

#if TinyJSON_ENABLE_FLOAT
template <>
struct ReadValue<float> {
    static Error apply(Type type, StringView raw, float& out) { return convertValue(type, raw, out); }
};

template <>
struct ReadValue<double> {
    static Error apply(Type type, StringView raw, double& out) { return convertValue(type, raw, out); }
};
#endif

template <typename T>
Error readValue(Type type, StringView raw, T& out) {
    return ReadValue<T>::apply(type, raw, out);
}

}  // namespace detail

}  // namespace TinyJSON

#endif  // TINYJSON_CONVERT_H
