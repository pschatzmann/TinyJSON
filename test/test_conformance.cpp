// Conformance (RFC 8259) and numeric boundaries, plus a stream far larger than the buffers.
#include <string.h>

#include "TestHarness.h"
#include "TinyJSON.h"

namespace testing {
extern size_t g_allocations;
}

namespace {

struct Case {
    const char* text;
    bool valid;
};

// Valid: must parse without error. Invalid: must produce an error.
// A byte order mark is rejected: RFC 8259 leaves it to the implementation.
const Case kCorpus[] = {
    {"[]", true},
    {"{}", true},
    {"[[]]", true},
    {"[{},[],\"\",0]", true},
    {"null", true},
    {"true", true},
    {"false", true},
    {"0", true},
    {"-0", true},
    {"-0.0", true},
    {"123456789012", true},
    {"0.1e-10", true},
    {"1E+2", true},
    {"-1.5e300", true},
    {"\"\"", true},
    {"\"\\u0000\"", true},
    {"\"\\\"\\\\\\/\\b\\f\\n\\r\\t\"", true},
    {"\"\xE2\x82\xAC\"", true},                 // euro sign, raw UTF-8
    {"\"\\uD834\\uDD1E\"", true},             // surrogate pair (U+1D11E)
    {" \t\r\n{ \"a\" : [ 1 , 2 ] } \n", true},  // whitespace is allowed around values
    {"[1,2]", true},
    {"{\"a\":{\"b\":{\"c\":[null,true,false]}}}", true},
    {"[1,]", false},
    {"{\"a\":1,}", false},
    {"[01]", false},
    {"1.", false},
    {".5", false},
    {"+1", false},
    {"-", false},
    {"NaN", false},
    {"Infinity", false},
    {"-Infinity", false},
    {"[1 2]", false},
    {"{\"a\" 1}", false},
    {"{a:1}", false},
    {"'a'", false},
    {"\"\\x\"", false},
    {"\"\\u12\"", false},
    {"\"\\uD800\"", false},                    // lone high surrogate
    {"\"\\uDC00\"", false},                    // lone low surrogate
    {"\"tab\there\"", false},                  // raw control character
    {"\"\xC3(\"", false},                      // invalid UTF-8
    {"\"\xC0\xAF\"", false},                   // overlong encoding
    {"\"\xED\xA0\x80\"", false},               // encoded surrogate
    {"[", false},
    {"{\"a\":1", false},
    {"\"abc", false},
    {"tru", false},
    {"nulll", false},
    {"/* comment */ {}", false},
    {"{} {}", false},
    {"\xEF\xBB\xBF{}", false},                 // byte order mark
    {"", false},
};

TinyJSON::Error firstError(const char* text, size_t* position = 0) {
    TinyJSON::Status s = TinyJSON::Reader::validate(text, strlen(text));
    if (position) *position = s.position;
    return s.error;
}

template <typename T>
TinyJSON::Error readFirst(const char* json, T& out) {
    TinyJSON::Error result = TinyJSON::Error::MissingValue;
    auto h = [&](const TinyJSON::Value& v) { result = v.read(out); };
    TinyJSON::Reader r;
    r.on("[]", h);
    TinyJSON::Status s = r.parse(json, strlen(json));
    return s.ok() ? result : s.error;
}

}  // namespace

TJ_TEST(rfc8259_corpus_accepts_and_rejects) {
    for (const Case& c : kCorpus) {
        TinyJSON::Error e = firstError(c.text);
        if (c.valid) {
            TJ_CHECK(e == TinyJSON::Error::None);
        } else {
            TJ_CHECK(e != TinyJSON::Error::None);
        }
    }
}

TJ_TEST(int32_boundaries) {
    int32_t v = 0;
    TJ_CHECK(readFirst("[2147483647]", v) == TinyJSON::Error::None);
    TJ_CHECK_EQ(v, 2147483647);
    TJ_CHECK(readFirst("[-2147483648]", v) == TinyJSON::Error::None);
    TJ_CHECK_EQ(v, -2147483647 - 1);
    TJ_CHECK(readFirst("[2147483648]", v) == TinyJSON::Error::OutOfRange);
    TJ_CHECK(readFirst("[-2147483649]", v) == TinyJSON::Error::OutOfRange);
}

TJ_TEST(uint32_boundaries) {
    uint32_t v = 0;
    TJ_CHECK(readFirst("[4294967295]", v) == TinyJSON::Error::None);
    TJ_CHECK_EQ(v, 4294967295u);
    TJ_CHECK(readFirst("[4294967296]", v) == TinyJSON::Error::OutOfRange);
    TJ_CHECK(readFirst("[-1]", v) == TinyJSON::Error::OutOfRange);
    TJ_CHECK(readFirst("[-0]", v) == TinyJSON::Error::None);
}

TJ_TEST(int64_and_uint64_boundaries) {
    int64_t s = 0;
    TJ_CHECK(readFirst("[9223372036854775807]", s) == TinyJSON::Error::None);
    TJ_CHECK(s == INT64_MAX);
    TJ_CHECK(readFirst("[-9223372036854775808]", s) == TinyJSON::Error::None);
    TJ_CHECK(s == INT64_MIN);
    TJ_CHECK(readFirst("[9223372036854775808]", s) == TinyJSON::Error::OutOfRange);
    TJ_CHECK(readFirst("[99999999999999999999999]", s) == TinyJSON::Error::OutOfRange);

    uint64_t u = 0;
    TJ_CHECK(readFirst("[18446744073709551615]", u) == TinyJSON::Error::None);
    TJ_CHECK(u == UINT64_MAX);
    TJ_CHECK(readFirst("[18446744073709551616]", u) == TinyJSON::Error::OutOfRange);
}

TJ_TEST(integer_targets_reject_fraction_and_exponent) {
    int32_t v = 0;
    TJ_CHECK(readFirst("[1.0]", v) == TinyJSON::Error::TypeMismatch);
    TJ_CHECK(readFirst("[1e3]", v) == TinyJSON::Error::TypeMismatch);
    TJ_CHECK(readFirst("[\"1\"]", v) == TinyJSON::Error::TypeMismatch);
}

#if TinyJSON_ENABLE_FLOAT
TJ_TEST(float_boundaries) {
    float f = 0;
    TJ_CHECK(readFirst("[3.4028234e38]", f) == TinyJSON::Error::None);
    TJ_CHECK(readFirst("[1e39]", f) == TinyJSON::Error::OutOfRange);
    TJ_CHECK(readFirst("[1e-50]", f) == TinyJSON::Error::None);
    TJ_CHECK_EQ(f, 0.0f);
    double d = 0;
    // Near DBL_MAX the result is not correctly rounded (D7), so stay inside the range.
    TJ_CHECK(readFirst("[1.7e308]", d) == TinyJSON::Error::None);
    TJ_CHECK(readFirst("[1e400]", d) == TinyJSON::Error::OutOfRange);
}
#endif

TJ_TEST(stream_much_larger_than_buffers_parses_in_bounded_memory) {
    // A generator source: [0,1,2,...] with 300,000 elements (about 2 MB).
    class Generator : public TinyJSON::Source {
    public:
        Generator() : state_(0), next_(0), digit_(0), len_(0), pos_(0), total_(300000) {}
        int read() {
            if (pos_ >= len_) {
                if (state_ == 0) {
                    buf_[0] = '[';
                    len_ = 1;
                    state_ = 1;
                } else if (next_ < total_) {
                    len_ = 0;
                    if (next_ > 0) buf_[len_++] = ',';
                    unsigned long v = next_++;
                    char tmp[12];
                    size_t n = 0;
                    do {
                        tmp[n++] = static_cast<char>('0' + v % 10);
                        v /= 10;
                    } while (v);
                    while (n) buf_[len_++] = tmp[--n];
                    state_ = 1;
                } else if (state_ == 1) {
                    buf_[0] = ']';
                    len_ = 1;
                    state_ = 2;
                } else {
                    return TinyJSON::kEndOfInput;
                }
                pos_ = 0;
            }
            return static_cast<unsigned char>(buf_[pos_++]);
        }
        int state_;
        unsigned long next_;
        int digit_;
        size_t len_;
        size_t pos_;
        size_t total_;
        char buf_[16];
    } gen;

    long count = 0;
    int64_t sum = 0;
    auto h = [&](const TinyJSON::Value& v) {
        int64_t x = 0;
        if (v.as(x)) sum += x;
        ++count;
    };
    TinyJSON::Reader r;
    TJ_CHECK(r.on("[]", h).ok());
    size_t before = testing::g_allocations;
    TinyJSON::Status s = r.parse(gen);
    TJ_CHECK(s.ok());
    TJ_CHECK_EQ(testing::g_allocations, before);
    TJ_CHECK_EQ(count, 300000);
    TJ_CHECK_EQ(sum, static_cast<int64_t>(300000) * 299999 / 2);
}
