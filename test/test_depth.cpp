// Nesting depth as a template parameter: BasicReader<N> and BasicWriter<N>.
#include <string.h>

#include "TestHarness.h"
#include "TinyJSON.h"

namespace {
// Builds `open` opening brackets followed by `open` closing ones.
size_t nested(char* buf, size_t cap, int open) {
    size_t n = 0;
    for (int i = 0; i < open && n + 1 < cap; ++i) buf[n++] = '[';
    for (int i = 0; i < open && n + 1 < cap; ++i) buf[n++] = ']';
    buf[n] = 0;
    return n;
}
}  // namespace

TJ_TEST(reader_depth_is_a_template_parameter) {
    char text[64];
    size_t len = nested(text, sizeof(text), 16);
    TJ_CHECK(BasicReader<16>::validate(text, len).ok());

    len = nested(text, sizeof(text), 17);
    TinyJSON::Status s = BasicReader<16>::validate(text, len);
    TJ_CHECK(s.error == TinyJSON::Error::NestingTooDeep);
    TJ_CHECK_EQ(s.position, 16u);
}

TJ_TEST(default_reader_keeps_the_default_depth) {
    char text[64];
    size_t len = nested(text, sizeof(text), TinyJSON_MAX_DEPTH);
    TJ_CHECK(TinyJSON::Reader::validate(text, len).ok());
    len = nested(text, sizeof(text), TinyJSON_MAX_DEPTH + 1);
    TJ_CHECK(TinyJSON::Reader::validate(text, len).error == TinyJSON::Error::NestingTooDeep);
    TJ_CHECK(TinyJSON::Reader::validate(text, len).position == static_cast<size_t>(TinyJSON_MAX_DEPTH));
}

TJ_TEST(shallow_reader_is_smaller) {
    TJ_CHECK(sizeof(BasicReader<2>) < sizeof(BasicReader<16>));
}

TJ_TEST(writer_depth_is_a_template_parameter) {
    char out[64];
    TinyJSON::BufferSink sink(out, sizeof(out));
    BasicWriter<3> w(sink);
    w.beginArray();
    w.beginArray();
    w.beginArray();
    TJ_CHECK(w.status().ok());
    w.beginArray();  // fourth level
    TJ_CHECK(w.status().error == TinyJSON::Error::NestingTooDeep);
}

TJ_TEST(deep_reader_parses_deep_documents) {
    // 16 levels of objects with a value at the bottom.
    char text[256];
    size_t n = 0;
    for (int i = 0; i < 16; ++i) n += snprintf(text + n, sizeof(text) - n, "{\"k\":");
    n += snprintf(text + n, sizeof(text) - n, "42");
    for (int i = 0; i < 16; ++i) text[n++] = '}';
    text[n] = 0;

    int32_t value = 0;
    BasicReader<16> r;
    TJ_CHECK(r.on("k.k.k.k.k.k.k.k.k.k.k.k.k.k.k.k", value).ok());
    TJ_CHECK(r.parse(text, n).ok());
    TJ_CHECK_EQ(value, 42);
}
