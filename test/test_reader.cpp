// Reader: path callbacks, containers, chunked strings, errors, abort, timeouts, streams.
#include <string.h>

#include "TestHarness.h"
#include "TinyJSON.h"

namespace {

// Records one character per callback: { } [ ] s n b z
struct Log {
    char text[128];
    size_t n;
    Log() : n(0) { text[0] = 0; }
    void add(char c) {
        if (n < sizeof(text) - 1) {
            text[n++] = c;
            text[n] = 0;
        }
    }
    bool is(const char* s) const { return strcmp(text, s) == 0; }
};

char code(TinyJSON::Type t) {
    switch (t) {
        case TinyJSON::Type::ObjectStart: return '{';
        case TinyJSON::Type::ObjectEnd: return '}';
        case TinyJSON::Type::ArrayStart: return '[';
        case TinyJSON::Type::ArrayEnd: return ']';
        case TinyJSON::Type::String: return 's';
        case TinyJSON::Type::Number: return 'n';
        case TinyJSON::Type::Boolean: return 'b';
        default: return 'z';
    }
}

// Stream stand-in: any type with int read(); returns -1 at end.
class MemStream {
public:
    explicit MemStream(const char* s) : s_(s), i_(0) {}
    int read() {
        if (s_[i_] == 0) return -1;
        return static_cast<unsigned char>(s_[i_++]);
    }

private:
    const char* s_;
    size_t i_;
};

// Source that times out once before every space (between tokens).
class SpaceTimeoutSource : public TinyJSON::Source {
public:
    explicit SpaceTimeoutSource(const char* s) : s_(s), i_(0), armed_(true), timeouts_(0) {}
    int read() {
        if (s_[i_] == 0) return TinyJSON::kEndOfInput;
        if (s_[i_] == ' ' && armed_) {
            armed_ = false;
            ++timeouts_;
            return TinyJSON::kTimeout;
        }
        armed_ = true;
        return static_cast<unsigned char>(s_[i_++]);
    }
    int timeouts() const { return timeouts_; }

private:
    const char* s_;
    size_t i_;
    bool armed_;
    int timeouts_;
};

}  // namespace

TJ_TEST(root_path_fires_once_for_whole_document) {
    Log log;
    auto h = [&log](const TinyJSON::Value& v) { log.add(code(v.type())); };
    TinyJSON::Reader r;
    TJ_CHECK(r.on("", h).ok());
    TinyJSON::Status s = r.parse("{\"a\":[1]}", 9);
    TJ_CHECK(s.ok());
    TJ_CHECK(log.is("{}"));
}

TJ_TEST(scalar_paths_in_nested_objects) {
    float voltage = 0;
    int32_t count = 0;
    Log ids;
    auto onVoltage = [&voltage](const TinyJSON::Value& v) { v.as(voltage); };
    auto onCount = [&count](const TinyJSON::Value& v) { v.as(count); };
    auto onId = [&ids](TinyJSON::StringView chunk, bool last) {
        for (size_t i = 0; i < chunk.size; ++i) ids.add(chunk.data[i]);
        if (last) ids.add('!');
    };
    const char* json = "{\"battery\":{\"voltage\":3.7,\"cells\":{\"count\":2}},\"id\":\"x\"}";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("battery.voltage", onVoltage).ok());
    TJ_CHECK(r.on("battery.cells.count", onCount).ok());
    TJ_CHECK(r.onString("id", onId).ok());
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(voltage > 3.69f && voltage < 3.71f);
    TJ_CHECK_EQ(count, 2);
    TJ_CHECK(ids.is("x!"));
}

TJ_TEST(array_paths_index_and_any) {
    float t[4] = {0, 0, 0, 0};
    int n = 0;
    int32_t second = 0;
    auto onT = [&](const TinyJSON::Value& v) { v.as(t[n++]); };
    auto onSecond = [&](const TinyJSON::Value& v) { v.as(second); };
    const char* json = "{\"readings\":[{\"t\":21.5},{\"t\":22.0}],\"values\":[10,20,30]}";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("readings[].t", onT).ok());
    TJ_CHECK(r.on("values[1]", onSecond).ok());
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(n, 2);
    TJ_CHECK(t[0] > 21.4f && t[0] < 21.6f);
    TJ_CHECK(t[1] > 21.9f && t[1] < 22.1f);
    TJ_CHECK_EQ(second, 20);

    int32_t all[3] = {0, 0, 0};
    int k = 0;
    auto onAll = [&](const TinyJSON::Value& v) { v.as(all[k++]); };
    TinyJSON::Reader r2;
    TJ_CHECK(r2.on("values[]", onAll).ok());
    TJ_CHECK(r2.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(k, 3);
    TJ_CHECK_EQ(all[2], 30);
}

TJ_TEST(containers_fire_start_and_end_before_children_are_matched) {
    Log log;
    Log child;
    auto onNet = [&log](const TinyJSON::Value& v) { log.add(code(v.type())); };
    auto onSsid = [&child](const TinyJSON::Value& v) { child.add(code(v.type())); };
    const char* json = "{\"network\":{\"ssid\":\"x\",\"ch\":6}}";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("network", onNet).ok());
    TJ_CHECK(r.on("network.ssid", onSsid).ok());
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(log.is("{}"));
    TJ_CHECK(child.is("s"));
}

TJ_TEST(key_match_requires_full_path) {
    int32_t v = 0;
    auto h = [&v](const TinyJSON::Value& x) { x.as(v); };
    const char* json = "{\"x\":{\"b\":1},\"a\":{\"b\":2},\"ab\":3,\"a\":{\"bb\":4}}";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("a.b", h).ok());
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(v, 2);
}

TJ_TEST(on_string_delivers_decoded_chunks) {
    int calls = 0;
    size_t total = 0;
    bool lastSeen = false;
    int lastCalls = 0;
    auto h = [&](TinyJSON::StringView chunk, bool last) {
        ++calls;
        total += chunk.size;
        if (last) {
            lastSeen = true;
            ++lastCalls;
        }
        if (chunk.size > TinyJSON_CHUNK_LENGTH) lastSeen = false;
    };
    const char* json = "{\"s\":\"0123456789abcdef0123456789abcdef01234567\"}";
    TinyJSON::Reader r;
    TJ_CHECK(r.onString("s", h).ok());
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(total, 40u);
    TJ_CHECK_EQ(calls, 3);
    TJ_CHECK_EQ(lastCalls, 1);
    TJ_CHECK(lastSeen);
}

TJ_TEST(on_string_chunks_keep_escapes_whole) {
    Log out;
    auto h = [&out](TinyJSON::StringView chunk, bool) {
        for (size_t i = 0; i < chunk.size; ++i) out.add(chunk.data[i]);
    };
    // 16 decoded bytes then an escaped quote and a surrogate pair at the chunk edge.
    const char* json = "{\"s\":\"0123456789abcde\\\"\\ud83d\\ude00\"}";
    TinyJSON::Reader r;
    TJ_CHECK(r.onString("s", h).ok());
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    // 15 ASCII bytes, '"', then the 4-byte UTF-8 for U+1F600.
    TJ_CHECK_EQ(out.n, 15u + 1u + 4u);
    TJ_CHECK(out.text[15] == '"');
    TJ_CHECK(static_cast<unsigned char>(out.text[16]) == 0xF0);
    TJ_CHECK(static_cast<unsigned char>(out.text[19]) == 0x80);
}

TJ_TEST(escaped_keys_and_decode) {
    char decoded[16];
    size_t size = 0;
    bool matched = false;
    auto h = [&](const TinyJSON::Value& v) {
        matched = true;
        size = v.decodedSize();
        TJ_CHECK(v.decode(decoded, sizeof(decoded)).ok());
    };
    const char* json = "{\"te\\u0073t\":\"a\\nb\\u00e9\"}";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("test", h).ok());
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(matched);
    TJ_CHECK_EQ(size, 5u);
    TJ_CHECK(memcmp(decoded, "a\nb\xC3\xA9", 5) == 0);
    TJ_CHECK(decoded[5] == 0);
}

TJ_TEST(handler_returning_false_aborts) {
    int calls = 0;
    auto h = [&calls](const TinyJSON::Value&) {
        ++calls;
        return false;
    };
    const char* json = "[1,2,3]";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("[]", h).ok());
    TinyJSON::Status s = r.parse(json, strlen(json));
    TJ_CHECK(s.error == TinyJSON::Error::Aborted);
    TJ_CHECK_EQ(calls, 1);
}

TJ_TEST(syntax_errors_report_position) {
    TinyJSON::Status s = TinyJSON::Reader::validate("{\"a\":", 5);
    TJ_CHECK(s.error == TinyJSON::Error::UnexpectedEnd);

    s = TinyJSON::Reader::validate("{} x", 4);
    TJ_CHECK(s.error == TinyJSON::Error::TrailingData);
    TJ_CHECK_EQ(s.position, 3u);

    s = TinyJSON::Reader::validate("{\"a\":,}", 7);
    TJ_CHECK(s.error == TinyJSON::Error::MissingValue);

    s = TinyJSON::Reader::validate("{\"a\" 1}", 7);
    TJ_CHECK(s.error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK_EQ(s.position, 5u);

    s = TinyJSON::Reader::validate("[1.]", 4);
    TJ_CHECK(s.error == TinyJSON::Error::InvalidNumber);
    TJ_CHECK_EQ(s.position, 3u);

    s = TinyJSON::Reader::validate("[01]", 4);
    TJ_CHECK(s.error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK_EQ(s.position, 2u);

    s = TinyJSON::Reader::validate("\"\\q\"", 4);
    TJ_CHECK(s.error == TinyJSON::Error::InvalidEscape);

    s = TinyJSON::Reader::validate("\"a\x01\"", 4);
    TJ_CHECK(s.error == TinyJSON::Error::UnexpectedCharacter);

    s = TinyJSON::Reader::validate("\"\xC3(\"", 4);
    TJ_CHECK(s.error == TinyJSON::Error::InvalidUtf8);

    s = TinyJSON::Reader::validate("\"\\ud800\"", 8);
    TJ_CHECK(s.error == TinyJSON::Error::InvalidUnicode);

    s = TinyJSON::Reader::validate("NaN", 3);
    TJ_CHECK(s.error == TinyJSON::Error::UnexpectedCharacter);

    s = TinyJSON::Reader::validate("[1,2] // comment", 16);
    TJ_CHECK(s.error == TinyJSON::Error::TrailingData);

    s = TinyJSON::Reader::validate("{\"a\":[1,{\"b\":null}]}", 20);
    TJ_CHECK(s.ok());
    s = TinyJSON::Reader::validate("", 0);
    TJ_CHECK(s.error == TinyJSON::Error::UnexpectedEnd);
}

TJ_TEST(nesting_depth_limit) {
    char ok[256];
    char* p = ok;
    for (int i = 0; i < TinyJSON_MAX_DEPTH; ++i) {
        memcpy(p, "[", 1);
        ++p;
    }
    for (int i = 0; i < TinyJSON_MAX_DEPTH; ++i) *p++ = ']';
    TJ_CHECK(TinyJSON::Reader::validate(ok, static_cast<size_t>(p - ok)).ok());

    char deep[256];
    char* q = deep;
    for (int i = 0; i < TinyJSON_MAX_DEPTH + 1; ++i) *q++ = '[';
    TinyJSON::Status s = TinyJSON::Reader::validate(deep, static_cast<size_t>(q - deep));
    TJ_CHECK(s.error == TinyJSON::Error::NestingTooDeep);
    TJ_CHECK_EQ(s.position, static_cast<size_t>(TinyJSON_MAX_DEPTH));
}

TJ_TEST(value_longer_than_buffer_is_buffer_too_small) {
    auto h = [](const TinyJSON::Value&) {};
    const char* json = "{\"s\":\"0123456789012345678901234567890123456789\"}";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("s", h).ok());
    TJ_CHECK(r.parse(json, strlen(json)).error == TinyJSON::Error::BufferTooSmall);
}

TJ_TEST(registration_errors) {
    auto h = [](const TinyJSON::Value&) {};
    TinyJSON::Reader r;
    TJ_CHECK(r.on("a", h).ok());
    TJ_CHECK(r.on("a", h).error == TinyJSON::Error::InvalidState);
    TJ_CHECK(r.on("a..b", h).error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK(r.on("a.[0]", h).error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK(r.on("a[", h).error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK(r.on("[x]", h).error == TinyJSON::Error::UnexpectedCharacter);

    static const char* names[] = {"p0", "p1", "p2", "p3", "p4", "p5", "p6", "p7", "p8"};
    TinyJSON::Reader full;
    for (int i = 0; i < TinyJSON_MAX_PATHS; ++i) TJ_CHECK(full.on(names[i], h).ok());
    TJ_CHECK(full.on(names[TinyJSON_MAX_PATHS], h).error == TinyJSON::Error::BufferTooSmall);
}

TJ_TEST(typed_conversions_report_errors) {
    int32_t i32 = 0;
    int64_t i64 = 0;
    bool b = false;
    int32_t asText = 0;
    TinyJSON::Error big = TinyJSON::Error::None;
    TinyJSON::Error asFloat = TinyJSON::Error::None;
    auto h = [&](const TinyJSON::Value& v) {
        if (v.type() == TinyJSON::Type::Number) {
            big = v.read(i32);
            v.read(i64);
            asFloat = v.read(b);
        } else if (v.type() == TinyJSON::Type::Boolean) {
            v.as(b);
        } else {
            v.read(asText);
        }
    };
    const char* json = "{\"n\":3000000000,\"t\":true,\"s\":\"x\"}";
    TinyJSON::Reader r;
    TJ_CHECK(r.on("n", h).ok());
    TJ_CHECK(r.on("t", h).ok());
    TJ_CHECK(r.on("s", h).ok());
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(big == TinyJSON::Error::OutOfRange);
    TJ_CHECK_EQ(i64, 3000000000LL);
    TJ_CHECK(b);
    TJ_CHECK_EQ(asText, 0);
}

TJ_TEST(timeouts_between_tokens_are_resumable) {
    int32_t total = 0;
    auto h = [&total](const TinyJSON::Value& v) { v.as(total); };
    const char* json = "  {  \"a\"  :  true  ,  \"n\" : 7  }  ";
    SpaceTimeoutSource src(json);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("n", h).ok());
    TinyJSON::Status s = r.parse(src);
    int resumes = 0;
    while (s.error == TinyJSON::Error::Timeout) {
        s = r.resume();
        ++resumes;
    }
    TJ_CHECK(s.ok());
    TJ_CHECK(src.timeouts() > 0);
    TJ_CHECK_EQ(resumes, src.timeouts());
    TJ_CHECK_EQ(total, 7);
}

TJ_TEST(timeout_inside_number_resumes) {
    // The source times out before the closing bracket, i.e. inside the number's
    // look-ahead. The partial number must survive the suspension.
    class Cut : public TinyJSON::Source {
    public:
        Cut() : i_(0), fired_(false) {}
        int read() {
            const char* s = "[12]";
            if (i_ == 3 && !fired_) {
                fired_ = true;
                return TinyJSON::kTimeout;
            }
            if (s[i_] == 0) return TinyJSON::kEndOfInput;
            return static_cast<unsigned char>(s[i_++]);
        }
        size_t i_;
        bool fired_;
    } cut;
    int32_t value = 0;
    auto h = [&value](const TinyJSON::Value& v) { v.as(value); };
    TinyJSON::Reader r;
    TJ_CHECK(r.on("[]", h).ok());
    TinyJSON::Status s = r.parse(cut);
    TJ_CHECK(s.error == TinyJSON::Error::Timeout);
    s = r.resume();
    TJ_CHECK(s.ok());
    TJ_CHECK_EQ(value, 12);
}

TJ_TEST(timeout_inside_string_resumes_with_escape_state) {
    // Suspends in the middle of an escape sequence (after the backslash).
    class Cut : public TinyJSON::Source {
    public:
        Cut() : i_(0), fired_(false) {}
        int read() {
            const char* s = "{\"k\":\"a\\u00e9b\"}";
            if (i_ == 7 && !fired_) {
                fired_ = true;
                return TinyJSON::kTimeout;
            }
            if (s[i_] == 0) return TinyJSON::kEndOfInput;
            return static_cast<unsigned char>(s[i_++]);
        }
        size_t i_;
        bool fired_;
    } cut;
    char decoded[8];
    size_t size = 0;
    auto h = [&](const TinyJSON::Value& v) {
        size = v.decodedSize();
        v.decode(decoded, sizeof(decoded));
    };
    TinyJSON::Reader r;
    TJ_CHECK(r.on("k", h).ok());
    TinyJSON::Status s = r.parse(cut);
    TJ_CHECK(s.error == TinyJSON::Error::Timeout);
    s = r.resume();
    TJ_CHECK(s.ok());
    TJ_CHECK_EQ(size, 4u);  // 'a', U+00E9 (2 bytes), 'b'
    TJ_CHECK(memcmp(decoded, "a\xC3\xA9" "b", 4) == 0);
}

TJ_TEST(stream_source_parses_with_paths) {
    int32_t n = 0;
    auto h = [&n](const TinyJSON::Value& v) { v.as(n); };
    MemStream ms("{\"x\":{\"n\":42}}");
    TinyJSON::StreamSource<MemStream> source(ms);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("x.n", h).ok());
    TJ_CHECK(r.parse(source).ok());
    TJ_CHECK_EQ(n, 42);
}

TJ_TEST(next_document_on_the_same_source_starts_at_the_peeked_byte) {
    // Two documents back to back: the first parse ends with TrailingData at the
    // '{' of the second, which must not be lost.
    int32_t a = 0;
    auto h = [&a](const TinyJSON::Value& v) { v.as(a); };
    const char text[] = "{\"a\":1}{\"a\":2}";
    TinyJSON::BufferSource src(text, sizeof(text) - 1);
    TinyJSON::Reader r;
    TJ_CHECK(r.on("a", h).ok());
    TJ_CHECK(r.parse(src).error == TinyJSON::Error::TrailingData);
    TJ_CHECK_EQ(a, 1);
    TJ_CHECK(r.parse(src).ok());
    TJ_CHECK_EQ(a, 2);
}

TJ_TEST(resume_without_parse_is_invalid_state) {
    TinyJSON::Reader r;
    TJ_CHECK(r.resume().error == TinyJSON::Error::InvalidState);
}

TJ_TEST(path_separator_can_be_changed_at_runtime) {
    float voltage = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.pathSeparator() == '.');
    TJ_CHECK(r.setPathSeparator('/').ok());
    TJ_CHECK(r.pathSeparator() == '/');
    TJ_CHECK(r.on("battery/voltage", voltage).ok());
    const char* json = "{\"battery\":{\"voltage\":3.7}}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(voltage > 3.69f && voltage < 3.71f);
}

TJ_TEST(path_separator_change_applies_to_registered_paths) {
    // "a.b" is a nested path under '.', but a single key under '/'.
    int32_t v = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("a.b", v).ok());
    TJ_CHECK(r.setPathSeparator('/').ok());
    const char* json = "{\"a.b\":5}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK_EQ(v, 5);
}

TJ_TEST(path_separator_change_is_refused_if_a_path_becomes_invalid) {
    // "a/[0]" is valid under '.' (the key is "a/"), but not under '/'.
    int32_t v = 0;
    TinyJSON::Reader r;
    TJ_CHECK(r.on("a/[0]", v).ok());
    TJ_CHECK(r.setPathSeparator('/').error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK(r.pathSeparator() == '.');
}

TJ_TEST(path_separator_rejects_reserved_characters) {
    TinyJSON::Reader r;
    TJ_CHECK(r.setPathSeparator('[').error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK(r.setPathSeparator(']').error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK(r.setPathSeparator('\\').error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK(r.setPathSeparator(0).error == TinyJSON::Error::UnexpectedCharacter);
    TJ_CHECK(r.pathSeparator() == '.');
}

TJ_TEST(path_separator_cannot_change_during_a_parse) {
    TinyJSON::Reader r;
    TinyJSON::Status during;
    auto h = [&](const TinyJSON::Value&) { during = r.setPathSeparator('/'); };
    TJ_CHECK(r.on("a", h).ok());
    const char* json = "{\"a\":1}";
    TJ_CHECK(r.parse(json, strlen(json)).ok());
    TJ_CHECK(during.error == TinyJSON::Error::InvalidState);
    TJ_CHECK(r.pathSeparator() == '.');
}
