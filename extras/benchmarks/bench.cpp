// Desktop throughput benchmark for the workloads in Specification section 11.4.
// Reports parse and write throughput and heap allocations per parse. Not part of CTest.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <chrono>

#include "TinyJSON.h"

static size_t g_allocs = 0;
void* operator new(size_t n) {
    ++g_allocs;
    void* p = malloc(n ? n : 1);
    if (!p) abort();
    return p;
}
void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }

namespace {

// Appends text into a caller buffer; never writes past it.
struct Appender {
    char* buf;
    size_t cap;
    size_t len;
    void add(const char* s) {
        while (*s && len + 1 < cap) buf[len++] = *s++;
        buf[len] = 0;
    }
    void addInt(long v) {
        char t[16];
        snprintf(t, sizeof(t), "%ld", v);
        add(t);
    }
};

// Small configuration: 5 properties.
size_t makeSmall(char* b, size_t cap) {
    Appender a{b, cap, 0};
    a.add("{\"name\":\"sensor1\",\"id\":42,\"enabled\":true,\"rate\":9.5,\"mode\":\"auto\"}");
    return a.len;
}

// Nested configuration: 5 levels.
size_t makeNested(char* b, size_t cap) {
    Appender a{b, cap, 0};
    a.add("{\"l1\":{\"l2\":{\"l3\":{\"l4\":{\"l5\":{\"value\":1}}}}}}");
    return a.len;
}

// Sensor object: 20 properties.
size_t makeSensor(char* b, size_t cap) {
    Appender a{b, cap, 0};
    a.add("{");
    for (int i = 0; i < 20; ++i) {
        if (i) a.add(",");
        a.add("\"p");
        a.addInt(i);
        a.add("\":");
        if (i % 3 == 0) {
            a.add("\"text value\"");
        } else if (i % 3 == 1) {
            a.add("12345");
        } else {
            a.add("-3.25e2");
        }
    }
    a.add("}");
    return a.len;
}

// Array of 500 numbers.
size_t makeArray500(char* b, size_t cap) {
    Appender a{b, cap, 0};
    a.add("{\"values\":[");
    for (int i = 0; i < 500; ++i) {
        if (i) a.add(",");
        a.addInt(i * 7);
    }
    a.add("]}");
    return a.len;
}

// About 10 KB: an array of sensor records.
size_t makeLarge(char* b, size_t cap) {
    Appender a{b, cap, 0};
    a.add("{\"records\":[");
    for (int i = 0; i < 100; ++i) {
        if (i) a.add(",");
        a.add("{\"id\":");
        a.addInt(i);
        a.add(",\"name\":\"node-");
        a.addInt(i);
        a.add("\",\"temperature\":21.5,\"tags\":[\"a\",\"b\",\"c\"],\"ok\":true}");
    }
    a.add("]}");
    return a.len;
}

struct Workload {
    const char* name;
    size_t (*make)(char*, size_t);
    const char* path;  // a path that matches something, so handlers run
};

struct Counter {
    long n;
    void operator()(const TinyJSON::Value& v) {
        int32_t x = 0;
        if (v.as(x)) n += x;
    }
};

// Runs fn until at least 0.3 s has passed; returns seconds per call.
template <typename Fn>
double timeIt(Fn fn, long& calls) {
    using clock = std::chrono::steady_clock;
    calls = 0;
    auto start = clock::now();
    double elapsed = 0;
    do {
        fn();
        ++calls;
        elapsed = std::chrono::duration<double>(clock::now() - start).count();
    } while (elapsed < 0.3);
    return elapsed / static_cast<double>(calls);
}

}  // namespace

int main() {
    static char doc[16384];
    static char out[32768];
    const Workload workloads[] = {
        {"small configuration (5 properties)", makeSmall, "rate"},
        {"nested configuration (5 levels)", makeNested, "l1.l2.l3.l4.l5.value"},
        {"sensor object (20 properties)", makeSensor, "p19"},
        {"array of 500 numbers", makeArray500, "values[]"},
        {"about 10 KB records", makeLarge, "records[].temperature"},
    };

    printf("sizeof(Reader)=%zu sizeof(Writer)=%zu\n\n", sizeof(TinyJSON::Reader),
           sizeof(TinyJSON::Writer));
    printf("%-36s %8s %12s %10s\n", "parse workload", "bytes", "parse MB/s", "allocs");

    for (const Workload& w : workloads) {
        size_t len = w.make(doc, sizeof(doc));

        // One parse with a counting handler: checks the path matches and counts allocations.
        Counter counter = {0};
        TinyJSON::Reader reader;
        reader.on(w.path, counter);
        size_t before = g_allocs;
        TinyJSON::Status st = reader.parse(doc, len);
        size_t allocs = g_allocs - before;
        if (!st.ok()) {
            printf("%s: parse failed (%d)\n", w.name, (int)st.error);
            return 1;
        }

        long calls = 0;
        double parseSec = timeIt([&]() {
            TinyJSON::Reader r;
            r.on(w.path, counter);
            r.parse(doc, len);
        }, calls);
        double parseMBs = (len / parseSec) / 1e6;
        printf("%-36s %8zu %12.1f %10zu\n", w.name, len, parseMBs, allocs);
    }

    // Writing: 500 numbers in an array plus one string member, into a fixed buffer.
    long wcalls = 0;
    size_t written = 0;
    double writeSec = timeIt([&]() {
        TinyJSON::BufferSink sink(out, sizeof(out));
        TinyJSON::Writer writer(sink);
        writer.beginObject();
        writer.beginArray("values");
        for (int i = 0; i < 500; ++i) writer.write(i * 7);
        writer.endArray();
        writer.write("name", "sensor1");
        writer.endObject();
        written = sink.size();
    }, wcalls);
    printf("\nwrite: 500-number array + string member -> %zu bytes at %.1f MB/s\n", written,
           (written / writeSec) / 1e6);
    return 0;
}
