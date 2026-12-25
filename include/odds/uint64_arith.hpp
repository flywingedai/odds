#pragma once

#include <cstdint>
#include <limits>
#include <numeric>

namespace odds {

/// Add `a + b` into `out`. Returns false on `uint64` overflow and leaves `out` unchanged.
inline bool try_add_uint64(std::uint64_t a, std::uint64_t b, std::uint64_t& out) {
    if (b > std::numeric_limits<std::uint64_t>::max() - a) {
        return false;
    }
    out = a + b;
    return true;
}

/// Subtract `b` from `a` into `out`. Returns false if `b > a`.
inline bool try_sub_uint64(std::uint64_t a, std::uint64_t b, std::uint64_t& out) {
    if (b > a) {
        return false;
    }
    out = a - b;
    return true;
}

/// Widen `a * b` to 128 bits.
inline unsigned __int128 mul_uint64_wide(std::uint64_t a, std::uint64_t b) {
    return static_cast<unsigned __int128>(a) * static_cast<unsigned __int128>(b);
}

/// Multiply `a * b` into `out`. Returns false on `uint64` overflow.
inline bool try_mul_uint64(std::uint64_t a, std::uint64_t b, std::uint64_t& out) {
    const unsigned __int128 product = mul_uint64_wide(a, b);
    if (product > std::numeric_limits<std::uint64_t>::max()) {
        return false;
    }
    out = static_cast<std::uint64_t>(product);
    return true;
}

/// Greatest common divisor of two `uint64` values.
inline std::uint64_t gcd_uint64(std::uint64_t a, std::uint64_t b) {
    return std::gcd(a, b);
}

}  // namespace odds
