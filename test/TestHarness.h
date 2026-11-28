// Minimal test harness (no external dependencies).
#ifndef TINYJSON_TEST_HARNESS_H
#define TINYJSON_TEST_HARNESS_H

#include <stdio.h>
#include <string.h>

namespace testing {

typedef void (*TestFn)();

struct Registry {
    static int add(const char* name, TestFn fn);
    static int count();
    static const char* name(int i);
    static TestFn fn(int i);
};

extern int g_failures;
extern int g_checks;

inline void reportFailure(const char* file, int line, const char* expr) {
    ++g_failures;
    printf("  FAILED %s:%d: %s\n", file, line, expr);
}

}  // namespace testing

#define TJ_TEST(name)                                                    \
    static void name();                                                  \
    static int name##_registered = testing::Registry::add(#name, name);  \
    static void name()

#define TJ_CHECK(cond)                                                   \
    do {                                                                 \
        ++testing::g_checks;                                             \
        if (!(cond)) testing::reportFailure(__FILE__, __LINE__, #cond);  \
    } while (0)

#define TJ_CHECK_EQ(a, b) TJ_CHECK((a) == (b))

#endif  // TINYJSON_TEST_HARNESS_H
