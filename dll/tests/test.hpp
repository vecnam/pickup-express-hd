#pragma once
#include <cstdio>
#include <functional>
#include <vector>

namespace pxtest {

struct Case {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<Case>& registry() {
    static std::vector<Case> cases;
    return cases;
}

inline int& failures() {
    static int count = 0;
    return count;
}

struct Register {
    Register(const char* name, void (*fn)()) { registry().push_back({name, fn}); }
};

}  // namespace pxtest

#define PX_CONCAT2(a, b) a##b
#define PX_CONCAT(a, b) PX_CONCAT2(a, b)
#define TEST(name)                                              \
    static void name();                                         \
    static pxtest::Register PX_CONCAT(reg_, name)(#name, name); \
    static void name()

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::printf("  FALHOU %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++pxtest::failures();                                            \
        }                                                                    \
    } while (0)
