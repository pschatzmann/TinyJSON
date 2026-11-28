// Typed targets: Reader::on(path, float&), on(path, int32_t&) and on(path, std::string&).
#include <cstdlib>
#include <string>
#include <vector>
#include <string.h>

#include "TestHarness.h"
#include "TinyJSON.h"

TJ_TEST(typed_float_and_int_targets_fill_automatically) {
    float voltage = 0;
    int32_t count = 0;
    int n = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("battery.voltage", voltage).ok());
    TJ_CHECK(r.on("battery.count", count).ok());
    TJ_CHECK(r.on("n", n).ok());
    const char* json = "{\"battery\":{\"voltage\":3.7,\"count\":2},\"n\":-7}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(voltage > 3.69f && voltage < 3.71f);
    TJ_CHECK_EQ(count, 2);
    TJ_CHECK_EQ(n, -7);
}

TJ_TEST(typed_target_keeps_the_last_matching_value) {
    float t = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("readings[].t", t).ok());
    const char* json = "{\"readings\":[{\"t\":21.5},{\"t\":22.0}]}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(t > 21.9f && t < 22.1f);
}

TJ_TEST(typed_target_reports_conversion_errors) {
    int32_t i = 0;
    TinyJSON::Reader r1;
    TJ_CHECK(r1.on("v", i).ok());
    TJ_CHECK(r1.parse("{\"v\":3.5}", 8).error == TinyJSON::Error::TypeMismatch);

    TinyJSON::Reader r2;
    TJ_CHECK(r2.on("v", i).ok());
    TJ_CHECK(r2.parse("{\"v\":3000000000}", 16).error == TinyJSON::Error::OutOfRange);

    float f = 0;
    TinyJSON::Reader r3;
    TJ_CHECK(r3.on("v", f).ok());
    TJ_CHECK(r3.parse("{\"v\":\"text\"}", 12).error == TinyJSON::Error::TypeMismatch);
    TJ_CHECK(r3.parse("{\"v\":[1]}", 9).error == TinyJSON::Error::TypeMismatch);

    TinyJSON::Reader r4;
    TJ_CHECK(r4.on("v", f).ok());
    TJ_CHECK(r4.parse("{\"v\":1e39}", 10).error == TinyJSON::Error::OutOfRange);
}

TJ_TEST(typed_string_target_takes_long_and_escaped_text) {
    std::string text = "stale";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("s", text).ok());
    const char* json = "{\"s\":\"a\\nb\\u00e9 0123456789012345678901234567890123456789012345678901234567890123456789\"}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    std::string expected = "a\nb\xC3\xA9 0123456789012345678901234567890123456789012345678901234567890123456789";
    TJ_CHECK(text == expected);
}

TJ_TEST(typed_string_target_replaces_on_each_occurrence) {
    std::string name;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("names[]", name).ok());
    const char* json = "{\"names\":[\"first\",\"\",\"last\"]}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(name == "last");
}

TJ_TEST(typed_string_target_rejects_non_strings) {
    std::string s;
    TinyJSON::Reader r1;
    TJ_CHECK(r1.on("v", s).ok());
    TJ_CHECK(r1.parse("{\"v\":12}", 8).error == TinyJSON::Error::TypeMismatch);

    TinyJSON::Reader r2;
    TJ_CHECK(r2.on("v", s).ok());
    TJ_CHECK(r2.parse("{\"v\":{\"x\":1}}", 14).error == TinyJSON::Error::TypeMismatch);
}

TJ_TEST(typed_targets_are_registered_like_handlers) {
    float f = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("x", f).ok());
    TJ_CHECK(r.on("x", f).error == TinyJSON::Error::InvalidState);
}

TJ_TEST(typed_vector_target_collects_array_values) {
    std::vector<float> t;
    std::vector<int32_t> values;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("readings[].t", t).ok());
    TJ_CHECK(r.on("values[]", values).ok());
    const char* json = "{\"readings\":[{\"t\":21.5},{\"t\":22.0}],\"values\":[10,20,30]}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(t.size(), 2u);
    TJ_CHECK(t[0] > 21.4f && t[0] < 21.6f);
    TJ_CHECK(t[1] > 21.9f && t[1] < 22.1f);
    TJ_CHECK_EQ(values.size(), 3u);
    TJ_CHECK_EQ(values[2], 30);
}

TJ_TEST(typed_vector_target_is_cleared_for_each_parse) {
    std::vector<int32_t> values;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("v[]", values).ok());
    TJ_CHECK(r.parse("{\"v\":[1,2,3]}", strlen("{\"v\":[1,2,3]}")).ok());
    TJ_CHECK_EQ(values.size(), 3u);
    TJ_CHECK(r.parse("{\"v\":[]}", strlen("{\"v\":[]}")).ok());
    TJ_CHECK_EQ(values.size(), 0u);
    TJ_CHECK(r.parse("{\"v\":[9]}", strlen("{\"v\":[9]}")).ok());
    TJ_CHECK_EQ(values.size(), 1u);
    TJ_CHECK_EQ(values[0], 9);
}

TJ_TEST(typed_vector_target_reports_element_errors) {
    std::vector<int32_t> values;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("v[]", values).ok());
    TJ_CHECK(r.parse("{\"v\":[1,\"x\"]}", 13).error == TinyJSON::Error::TypeMismatch);
}

TJ_TEST(array_target_fills_storage_and_reports_size) {
    float storage[4] = {0, 0, 0, 0};
    TinyJSON::Array<float> temps(storage, 4);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("readings[].t", temps).ok());
    const char* json = "{\"readings\":[{\"t\":1.5},{\"t\":2.5},{\"t\":3.5}]}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(temps.size(), 3u);
    TJ_CHECK(temps[0] > 1.4f && temps[0] < 1.6f);
    TJ_CHECK(temps[2] > 3.4f && temps[2] < 3.6f);
    TJ_CHECK_EQ(temps.capacity(), 4u);
}

TJ_TEST(array_target_overflow_is_buffer_too_small) {
    int32_t storage[2] = {0, 0};
    TinyJSON::Array<int32_t> values(storage, 2);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("v[]", values).ok());
    const char* json = "{\"v\":[1,2,3]}";
    TJ_CHECK(r.parse(json, strlen(json)).error == TinyJSON::Error::BufferTooSmall);
    TJ_CHECK_EQ(values.size(), 2u);
}

TJ_TEST(array_target_is_cleared_for_each_parse) {
    int32_t storage[4] = {0, 0, 0, 0};
    TinyJSON::Array<int32_t> values(storage, 4);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("v[]", values).ok());
    TJ_CHECK(r.parse("{\"v\":[7,8]}", strlen("{\"v\":[7,8]}")).ok());
    TJ_CHECK_EQ(values.size(), 2u);
    TJ_CHECK(r.parse("{\"v\":[]}", strlen("{\"v\":[]}")).ok());
    TJ_CHECK(values.empty());
}

namespace {
// STL-style allocator that counts requests (static counters, shared by all copies).
template <typename T>
class CountingAllocator {
public:
    typedef T value_type;
    static int allocs;
    static int releases;
    T* allocate(size_t n) {
        ++allocs;
        return static_cast<T*>(std::malloc(n * sizeof(T)));
    }
    void deallocate(T* p, size_t) {
        ++releases;
        std::free(p);
    }
};
template <typename T> int CountingAllocator<T>::allocs = 0;
template <typename T> int CountingAllocator<T>::releases = 0;
}  // namespace

TJ_TEST(array_with_static_buffer_allocator_fills_without_heap) {
    TinyJSON::Array<int32_t, TinyJSON::StaticBuffer<int32_t, 4> > values(
        TinyJSON::StaticBuffer<int32_t, 4>(), 4);
    TJ_CHECK_EQ(values.capacity(), 4u);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("v[]", values).ok());
    TJ_CHECK(r.parse("{\"v\":[5,6,7]}", strlen("{\"v\":[5,6,7]}")).ok());
    TJ_CHECK_EQ(values.size(), 3u);
    TJ_CHECK_EQ(values[1], 6);
}

TJ_TEST(array_takes_capacity_with_default_allocator) {
    // Array<T, Alloc>(n): the allocator is default-constructed, as in std::vector<T>(n).
    TinyJSON::Array<float, std::allocator<float> > temps(3);
    TJ_CHECK_EQ(temps.capacity(), 3u);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("readings[].t", temps).ok());
    TJ_CHECK(r.parse("{\"readings\":[{\"t\":1.5}]}", strlen("{\"readings\":[{\"t\":1.5}]}")).ok());
    TJ_CHECK_EQ(temps.size(), 1u);
}

TJ_TEST(array_with_std_allocator_is_stl_compatible) {
    TinyJSON::Array<float, std::allocator<float> > temps(std::allocator<float>(), 3);
    TJ_CHECK_EQ(temps.capacity(), 3u);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("readings[].t", temps).ok());
    TJ_CHECK(r.parse("{\"readings\":[{\"t\":1.5},{\"t\":2.5}]}",
                     strlen("{\"readings\":[{\"t\":1.5},{\"t\":2.5}]}")).ok());
    TJ_CHECK_EQ(temps.size(), 2u);
    TJ_CHECK(temps[1] > 2.4f && temps[1] < 2.6f);
}

TJ_TEST(array_releases_allocator_storage_on_destruction) {
    CountingAllocator<float>::allocs = 0;
    CountingAllocator<float>::releases = 0;
    {
        TinyJSON::Array<float, CountingAllocator<float> > values(CountingAllocator<float>(), 8);
        TJ_CHECK_EQ(CountingAllocator<float>::allocs, 1);
        TJ_CHECK_EQ(values.capacity(), 8u);
        TJ_CHECK(values.append(1.0f));
    }
    TJ_CHECK_EQ(CountingAllocator<float>::releases, 1);
}

TJ_TEST(array_with_exhausted_allocator_has_no_capacity) {
    // The static buffer holds 2 values; asking for 100 gives no storage at all.
    TinyJSON::Array<int32_t, TinyJSON::StaticBuffer<int32_t, 2> > big(
        TinyJSON::StaticBuffer<int32_t, 2>(), 100);
    TJ_CHECK_EQ(big.capacity(), 0u);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("v[]", big).ok());
    TJ_CHECK(r.parse("{\"v\":[1]}", strlen("{\"v\":[1]}")).error == TinyJSON::Error::BufferTooSmall);
}
