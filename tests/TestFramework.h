#pragma once
// A very small self-contained test framework (no third-party dependency).

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace testfw {

struct TestCase {
    const char* name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failureCount() {
    static int failures = 0;
    return failures;
}

inline int& checkCount() {
    static int checks = 0;
    return checks;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> body) { registry().push_back({name, body}); }
};

inline void check(bool ok, const char* expression, const char* file, int line) {
    ++checkCount();
    if (!ok) {
        ++failureCount();
        std::printf("    CHECK FAILED: %s  (%s:%d)\n", expression, file, line);
    }
}

inline int runAll(const char* suite) {
    int failedTests = 0;
    std::printf("== %s ==\n", suite);
    for (const TestCase& test : registry()) {
        const int before = failureCount();
        test.body();
        const bool passed = failureCount() == before;
        if (!passed) ++failedTests;
        std::printf("[%s] %s\n", passed ? "PASS" : "FAIL", test.name);
    }
    std::printf("%s: %zu tests, %d failed, %d checks\n", suite, registry().size(), failedTests,
                checkCount());
    return failedTests == 0 ? 0 : 1;
}

}  // namespace testfw

#define TEST_CASE(name)                                          \
    static void name();                                          \
    static const testfw::Registrar name##_registrar(#name, name); \
    static void name()

#define CHECK(expr) testfw::check(static_cast<bool>(expr), #expr, __FILE__, __LINE__)
#define CHECK_NEAR(a, b, eps) CHECK(std::fabs((a) - (b)) <= (eps))
