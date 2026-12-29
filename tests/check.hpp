#pragma once

#include <cstdlib>
#include <iostream>

// Stops at the first broken expectation. Unlike assert, it stays on in release builds.
#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            std::cerr << __FILE__ << ':' << __LINE__ << ": " << #condition << '\n'; \
            std::exit(EXIT_FAILURE);                                                \
        }                                                                           \
    } while (false)
