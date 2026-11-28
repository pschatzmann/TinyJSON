// Path separator set to '/' (this file is built into its own executable, see test/CMakeLists.txt).
#include <string.h>

#include "TestHarness.h"
#include "TinyJSON.h"

TJ_TEST(slash_separator_addresses_nested_members) {
    float voltage = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("battery/voltage", voltage).ok());
    const char* json = "{\"battery\":{\"voltage\":3.7}}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(voltage > 3.69f && voltage < 3.71f);
}

TJ_TEST(slash_separator_works_with_arrays) {
    float t = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("readings[]/t", t).ok());
    const char* json = "{\"readings\":[{\"t\":1.5},{\"t\":2.5}]}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(t > 2.4f && t < 2.6f);
}

TJ_TEST(dot_is_an_ordinary_key_character_with_slash_separator) {
    int32_t v = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("a.b", v).ok());
    const char* json = "{\"a.b\":7}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(v, 7);
}

TJ_TEST(dot_is_not_a_separator_with_slash_separator) {
    int32_t v = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("a.b", v).ok());
    const char* json = "{\"a\":{\"b\":7}}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(v, 0);   // "a.b" is a single key here, so the nested "b" does not match
}

TJ_TEST(malformed_slash_paths_are_rejected) {
    float f = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("a//b", f).error == TinyJSON::Error::UnexpectedCharacter);
    TinyJSON::Reader r2;
    TJ_CHECK(r2.on("/a", f).error == TinyJSON::Error::UnexpectedCharacter);
    TinyJSON::Reader r3;
    TJ_CHECK(r3.on("a/", f).error == TinyJSON::Error::UnexpectedCharacter);
}
