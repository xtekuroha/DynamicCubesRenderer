#pragma once

#include <cmath>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dcr::test {

struct TestCase {
    std::string_view name;
    void (*function)();
};

struct Failure {
    std::string message;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline bool registerTest(std::string_view name, void (*function)()) {
    registry().push_back({name, function});
    return true;
}

inline void check(bool condition, std::string_view expression, const char* file, int line) {
    if (!condition) {
        std::ostringstream message;
        message << file << ':' << line << " check failed: " << expression;
        throw Failure{message.str()};
    }
}

inline void checkNear(double actual, double expected, double tolerance, std::string_view expression, const char* file,
                      int line) {
    if (!std::isfinite(actual) || std::abs(actual - expected) > tolerance) {
        std::ostringstream message;
        message << file << ':' << line << " check failed: " << expression << " (actual " << actual << ", expected "
                << expected << ", tolerance " << tolerance << ')';
        throw Failure{message.str()};
    }
}

} // namespace dcr::test

#define DCR_TEST_CASE(name)                                                                                            \
    static void name();                                                                                                \
    static const bool name##_registered = ::dcr::test::registerTest(#name, &name);                                     \
    static void name()

#define DCR_CHECK(expression) ::dcr::test::check(static_cast<bool>(expression), #expression, __FILE__, __LINE__)
#define DCR_CHECK_NEAR(actual, expected, tolerance)                                                                    \
    ::dcr::test::checkNear(static_cast<double>(actual), static_cast<double>(expected), static_cast<double>(tolerance), \
                           #actual " ~= " #expected, __FILE__, __LINE__)

int main() {
    int failures = 0;
    for (const ::dcr::test::TestCase& test : ::dcr::test::registry()) {
        try {
            test.function();
            std::cout << "[ PASS ] " << test.name << '\n';
        } catch (const ::dcr::test::Failure& failure) {
            ++failures;
            std::cerr << "[ FAIL ] " << test.name << ": " << failure.message << '\n';
        } catch (const std::exception& exception) {
            ++failures;
            std::cerr << "[ FAIL ] " << test.name << ": unexpected exception: " << exception.what() << '\n';
        } catch (...) {
            ++failures;
            std::cerr << "[ FAIL ] " << test.name << ": unknown exception\n";
        }
    }

    if (::dcr::test::registry().empty()) {
        std::cerr << "No tests were registered.\n";
        return 1;
    }
    if (failures != 0) {
        std::cerr << failures << " test(s) failed.\n";
        return 1;
    }
    std::cout << ::dcr::test::registry().size() << " test(s) passed.\n";
    return 0;
}
