#pragma once

#include <iostream>

inline int g_failures = 0;

inline void expect(bool cond, const char* message) {
    if (!cond) {
        std::cerr << "FAIL: " << message << '\n';
        ++g_failures;
    }
}

inline int finish_tests(const char* suite) {
    if (g_failures != 0) {
        std::cerr << g_failures << " checks failed in " << suite << '\n';
        return 1;
    }
    std::cout << suite << " passed\n";
    return 0;
}
