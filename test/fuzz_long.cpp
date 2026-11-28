// Long-running mutation fuzzer (manual target, not run by ctest).
// Usage: tinyjson_fuzz [iterations] [seed]. Build with TINYJSON_SANITIZE=ON to catch memory errors.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    "{\"values\":[10,20,30,{\"x\":\"y\"}],\"k\":{\"l\":{\"m\":[true,false,null]}}}",
};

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

// Runs every kind of handler over the input, resuming through timeouts.
bool runOne(const char* json, size_t len) {
    TinyJSON::Reader r;
    int32_t n = 0;
    float f = 0;
    char tmp[8];
    auto onAny = [&](const TinyJSON::Value& v) {
        v.as(n);
        v.as(f);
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
    return s.error != TinyJSON::Error::Timeout;
}

}  // namespace

int main(int argc, char** argv) {
    long iterations = argc > 1 ? atol(argv[1]) : 1000000L;
    uint32_t seed = argc > 2 ? static_cast<uint32_t>(strtoul(argv[2], 0, 10)) : 1u;
    Lcg rng(seed);
    char buf[512];
    const size_t nseeds = sizeof(kSeeds) / sizeof(kSeeds[0]);
    long ok = 0;
    for (long it = 0; it < iterations; ++it) {
        const char* seedText = kSeeds[it % nseeds];
        size_t len = strlen(seedText);
        memcpy(buf, seedText, len);
        int edits = 1 + static_cast<int>(rng.next() % 6);
        for (int e = 0; e < edits; ++e) len = mutate(rng, buf, len, sizeof(buf));
        if (runOne(buf, len)) ++ok;
    }
    printf("fuzz: %ld iterations, seed %u, completed without timeout: %ld\n", iterations, seed, ok);
    return 0;
}
