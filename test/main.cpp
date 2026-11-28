// Test runner. Also counts heap allocations so that tests can assert that the
// library's parse and write paths do not allocate.
#include <stdio.h>
#include <stdlib.h>

#include "TestHarness.h"

namespace testing {

int g_failures = 0;
int g_checks = 0;
size_t g_allocations = 0;

namespace {
const int kMaxTests = 256;
const char* g_names[kMaxTests];
TestFn g_fns[kMaxTests];
int g_count = 0;
}  // namespace

int Registry::add(const char* name, TestFn fn) {
    if (g_count < kMaxTests) {
        g_names[g_count] = name;
        g_fns[g_count] = fn;
        ++g_count;
    }
    return 0;
}
int Registry::count() { return g_count; }
const char* Registry::name(int i) { return g_names[i]; }
TestFn Registry::fn(int i) { return g_fns[i]; }

}  // namespace testing

void* operator new(size_t size) {
    ++testing::g_allocations;
    void* p = malloc(size ? size : 1);
    if (p == 0) abort();
    return p;
}

void operator delete(void* p) noexcept { free(p); }
void operator delete(void* p, size_t) noexcept { free(p); }

void* operator new[](size_t size) {
    ++testing::g_allocations;
    void* p = malloc(size ? size : 1);
    if (p == 0) abort();
    return p;
}

void operator delete[](void* p) noexcept { free(p); }
void operator delete[](void* p, size_t) noexcept { free(p); }

int main() {
    using namespace testing;
    int failedTests = 0;
    for (int i = 0; i < Registry::count(); ++i) {
        int before = g_failures;
        printf("[ RUN  ] %s\n", Registry::name(i));
        Registry::fn(i)();
        if (g_failures != before) {
            ++failedTests;
            printf("[ FAIL ] %s\n", Registry::name(i));
        } else {
            printf("[  OK  ] %s\n", Registry::name(i));
        }
    }
    printf("\n%d tests, %d checks, %d failed tests\n", Registry::count(), g_checks, failedTests);
    return failedTests == 0 ? 0 : 1;
}
