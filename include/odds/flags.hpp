#pragma once

#include <cstdint>

namespace odds {

/// Collision policy for add and merge: keep existing data, or combine payloads.
enum class AddMode {
    weight_only,
    combine,
    combine_in_place,
};

/// Bitset for extend-style collision modes.
enum class OddsFlags : std::uint64_t {
    add_default = 0,
    add_combine = 1u << 0,
    add_combine_in_place = 1u << 1,
    /// Reserved. Unused by `extend_odds` and `extend_odds_parallel`.
    convolve_in_place = 1u << 2,
};

constexpr OddsFlags operator|(OddsFlags a, OddsFlags b) {
    return static_cast<OddsFlags>(static_cast<std::uint64_t>(a) |
                                  static_cast<std::uint64_t>(b));
}

constexpr bool has_flag(OddsFlags flags, OddsFlags mask) {
    return (static_cast<std::uint64_t>(flags) & static_cast<std::uint64_t>(mask)) != 0;
}

}  // namespace odds
