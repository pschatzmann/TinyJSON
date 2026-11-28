// Writer: output format, escaping, numbers, call sequence errors and sink limits.
#include <string.h>

#include "TestHarness.h"
#include "TinyJSON.h"

namespace {

// Writes into a buffer and returns the text for comparison.
struct Out {
    char buf[256];
    TinyJSON::BufferSink sink;
    Out() : sink(buf, sizeof(buf)) { buf[0] = 0; }
    bool equals(const char* expected) const {
        size_t n = strlen(expected);
        return sink.size() == n && memcmp(buf, expected, n) == 0;
    }
};

}  // namespace

TJ_TEST(writes_nested_objects_and_arrays) {
    Out o;
    TinyJSON::Writer w(o.sink);
    w.beginObject();
    w.write("device", "sensor1");
    w.beginObject("wifi");
    w.write("ssid", "MyNetwork");
    w.write("channel", 6);
    w.endObject();
    w.beginArray("values");
    w.write(10);
    w.write(20);
    w.write(30);
    w.endArray();
    w.writeNull("none");
    w.write("ok", true);
    w.endObject();
    TJ_CHECK(w.status().ok());
    TJ_CHECK(o.equals("{\"device\":\"sensor1\",\"wifi\":{\"ssid\":\"MyNetwork\",\"channel\":6},"
                      "\"values\":[10,20,30],\"none\":null,\"ok\":true}"));
}

TJ_TEST(writes_empty_containers_and_root_scalar) {
    Out o;
    TinyJSON::Writer w(o.sink);
    w.beginArray();
    w.beginObject();
    w.endObject();
    w.beginArray();
    w.endArray();
    w.endArray();
    TJ_CHECK(o.equals("[{},[]]"));

    Out o2;
    TinyJSON::Writer w2(o2.sink);
    w2.write("scalar");
    TJ_CHECK(o2.equals("\"scalar\""));
}

TJ_TEST(escapes_control_characters_and_unicode) {
    Out o;
    TinyJSON::Writer w(o.sink);
    w.write("a\"b\\c\n\t\x01\xC3\xA9");
    TJ_CHECK(w.status().ok());
    TJ_CHECK(o.equals("\"a\\\"b\\\\c\\n\\t\\u0001\xC3\xA9\""));
}

TJ_TEST(invalid_utf8_is_rejected) {
    Out o;
    TinyJSON::Writer w(o.sink);
    w.write("\xC3(");
    TJ_CHECK(w.status().error == TinyJSON::Error::InvalidUtf8);
}

TJ_TEST(integer_formats) {
    Out o;
    TinyJSON::Writer w(o.sink);
    w.beginArray();
    w.write(0);
    w.write(-1);
    w.write(static_cast<long long>(-9223372036854775807LL - 1));
    w.write(18446744073709551615ULL);
    w.endArray();
    TJ_CHECK(w.status().ok());
    TJ_CHECK(o.equals("[0,-1,-9223372036854775808,18446744073709551615]"));
}

#if TinyJSON_ENABLE_FLOAT
TJ_TEST(float_formats) {
    Out o;
    TinyJSON::Writer w(o.sink);
    w.beginArray();
    w.write(21.5);
    w.write(-0.25);
    w.write(0.0);
    w.write(1.0);
    w.write(1e-7);
    w.write(1.5e15);
    w.endArray();
    TJ_CHECK(w.status().ok());
    TJ_CHECK(o.equals("[21.5,-0.25,0,1,1e-7,1.5e+15]"));

    Out bad;
    TinyJSON::Writer w2(bad.sink);
    w2.write(1.0 / 0.0);
    TJ_CHECK(w2.status().error == TinyJSON::Error::InvalidNumber);
    TJ_CHECK_EQ(bad.sink.size(), 0u);
}
#endif

TJ_TEST(invalid_call_sequences_are_reported) {
    {
        Out o;
        TinyJSON::Writer w(o.sink);
        w.beginObject();
        w.write(1);  // object member without key
        TJ_CHECK(w.status().error == TinyJSON::Error::InvalidState);
    }
    {
        Out o;
        TinyJSON::Writer w(o.sink);
        w.beginArray();
        w.write("k", 1);  // array element with key
        TJ_CHECK(w.status().error == TinyJSON::Error::InvalidState);
    }
    {
        Out o;
        TinyJSON::Writer w(o.sink);
        w.beginObject();
        w.endArray();
        TJ_CHECK(w.status().error == TinyJSON::Error::InvalidState);
    }
    {
        Out o;
        TinyJSON::Writer w(o.sink);
        w.write(1);
        w.write(2);  // second root value
        TJ_CHECK(w.status().error == TinyJSON::Error::InvalidState);
    }
}

TJ_TEST(errors_are_sticky_and_report_position) {
    Out o;
    TinyJSON::Writer w(o.sink);
    w.beginArray();
    w.write(1);
    w.endObject();  // error: array is not an object
    size_t written = o.sink.size();
    w.write(2);     // ignored
    w.endArray();   // ignored
    TJ_CHECK(w.status().error == TinyJSON::Error::InvalidState);
    TJ_CHECK_EQ(w.status().position, written);
    TJ_CHECK(o.sink.size() == written);
}

TJ_TEST(nesting_limit_is_enforced) {
    Out o;
    TinyJSON::Writer w(o.sink);
    for (int i = 0; i < TinyJSON_MAX_DEPTH + 1; ++i) w.beginArray();
    TJ_CHECK(w.status().error == TinyJSON::Error::NestingTooDeep);
}

TJ_TEST(buffer_exhaustion_is_reported_without_overrun) {
    char small[8];
    memset(small, 'x', sizeof(small));
    TinyJSON::BufferSink sink(small, 6);
    TinyJSON::Writer w(sink);
    w.beginArray();
    w.write("abcdef");  // needs 8 bytes
    TJ_CHECK(w.status().error == TinyJSON::Error::BufferTooSmall);
    TJ_CHECK(small[6] == 'x' && small[7] == 'x');
}
