// Allocation checks: parsing and writing must not call operator new.
#include <string.h>

#include "TestHarness.h"
#include "TinyJSON.h"

namespace testing {
extern size_t g_allocations;
}

TJ_TEST(parsing_does_not_allocate) {
    const char* json = "{\"battery\":{\"voltage\":3.7,\"cells\":[{\"count\":2},{\"count\":3}]},"
                       "\"device\":\"sensor1\",\"ok\":true,\"none\":null}";
    float v = 0;
    int32_t c = 0;
    bool b = false;
    auto onV = [&v](const TinyJSON::Value& x) { x.as(v); };
    auto onC = [&c](const TinyJSON::Value& x) { x.as(c); };
    auto onB = [&b](const TinyJSON::Value& x) { x.as(b); };
    auto onD = [](TinyJSON::StringView, bool) {};
    TinyJSON::Reader r;
    TJ_CHECK(r.on("battery.voltage", onV).ok());
    TJ_CHECK(r.on("battery.cells[].count", onC).ok());
    TJ_CHECK(r.on("ok", onB).ok());
    TJ_CHECK(r.onString("device", onD).ok());
    size_t before = testing::g_allocations;
    TinyJSON::Status s = r.parse(json, strlen(json));
    TJ_CHECK(s.ok());
    TJ_CHECK_EQ(testing::g_allocations, before);
}

TJ_TEST(writing_does_not_allocate) {
    char buf[128];
    TinyJSON::BufferSink sink(buf, sizeof(buf));
    size_t before = testing::g_allocations;
    TinyJSON::Writer w(sink);
    w.beginObject();
    w.write("a", "text\n");
    w.write("n", 42);
    w.beginArray("xs");
    w.write(1.5);
    w.endArray();
    w.endObject();
    TJ_CHECK(w.status().ok());
    TJ_CHECK_EQ(testing::g_allocations, before);
}

TJ_TEST(reader_object_size_is_bounded) {
    // Documents the fixed memory of a Reader; the exact figure is reported by
    // the desktop example, not asserted here.
    TJ_CHECK(sizeof(TinyJSON::Reader) < 4096);
    TJ_CHECK(sizeof(TinyJSON::Writer) < 256);
}
