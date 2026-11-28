// Deterministic mutation fuzzing: the reader must always return a status and
// never crash or hang. Run under sanitizers (TINYJSON_SANITIZE=ON) for memory checks.
#include <string.h>

#include "TestHarness.h"
#include "TinyJSON.h"

namespace {

class Lcg {
public:
    explicit Lcg(uint32_t seed) : state_(seed) {}
    uint32_t next() {
        state_ = state_ * 1664525u + 1013904223u;
        return state_ >> 8;
    }

private:
    uint32_t state_;
};

const char* kSeeds[] = {
    "{\"battery\":{\"voltage\":3.7,\"cells\":{\"count\":2}},\"device\":\"sensor1\"}",
    "[{\"t\":21.5},{\"t\":22.0},[1,2,[3]]]",
    "{\"s\":\"a\\nb\\u00e9\\ud83d\\ude00\",\"n\":-12.5e+3,\"b\":false,\"z\":null}",
};

// Mutates buf in place (one random edit) and returns the new length.
size_t mutate(Lcg& rng, char* buf, size_t len, size_t cap) {
    static const char alphabet[] = "{}[]\",:\\ua0129.-+eE tfn\x01\xff";
    uint32_t op = rng.next() % 3;
    size_t pos = len == 0 ? 0 : rng.next() % len;
    char c = alphabet[rng.next() % (sizeof(alphabet) - 1)];
    if (op == 0 && len > 0) {
        buf[pos] = c;
        return len;
    }
    if (op == 1 && len + 1 < cap) {
        memmove(buf + pos + 1, buf + pos, len - pos);
        buf[pos] = c;
        return len + 1;
    }
    if (len > 0) {
        memmove(buf + pos, buf + pos + 1, len - pos - 1);
        return len - 1;
    }
    return len;
}

void runOne(const char* json, size_t len) {
    TinyJSON::Reader r;
    int32_t n = 0;
    float f = 0;
    auto onAny = [&](const TinyJSON::Value& v) {
        v.as(n);
        v.as(f);
        char tmp[8];
        v.decode(tmp, sizeof(tmp));
    };
    auto onChunk = [](TinyJSON::StringView, bool) {};
    r.on("", onAny);
    r.on("battery.cells.count", onAny);
    r.on("readings[].t", onAny);
    r.on("[2]", onAny);
    r.onString("device", onChunk);
    r.onString("s", onChunk);
    TinyJSON::Status s = r.parse(json, len);
    while (s.error == TinyJSON::Error::Timeout) s = r.resume();
    TJ_CHECK(s.error != TinyJSON::Error::Timeout);
}

}  // namespace

TJ_TEST(fuzz_mutated_documents_never_crash) {
    Lcg rng(12345u);
    char buf[256];
    const int iterations = 4000;
    for (int it = 0; it < iterations; ++it) {
        const char* seed = kSeeds[it % 3];
        size_t len = strlen(seed);
        memcpy(buf, seed, len);
        int edits = 1 + static_cast<int>(rng.next() % 4);
        for (int e = 0; e < edits; ++e) len = mutate(rng, buf, len, sizeof(buf));
        runOne(buf, len);
    }
    TJ_CHECK(true);
}

TJ_TEST(fuzz_random_bytes_never_crash) {
    Lcg rng(777u);
    char buf[64];
    for (int it = 0; it < 2000; ++it) {
        size_t len = rng.next() % sizeof(buf);
        for (size_t i = 0; i < len; ++i) buf[i] = static_cast<char>(rng.next() & 0xFF);
        TinyJSON::Reader r;
        TinyJSON::Status s = r.parse(buf, len);
        TJ_CHECK(s.error != TinyJSON::Error::Timeout);
    }
}
