#pragma once

/// Umbrella header for the odds library.
///
/// Include this to use the weight backends: `OddsUint64`, `OddsFloat64`,
/// `OddsLongDouble`, and `OddsBigInt`.
///
/// Prefer the `make_*` helpers when you only need a hash hook:
///
/// ```cpp
/// auto hash = [](const std::string& s) { return s; };
/// auto dist = odds::make_uint64<std::string, std::string>(hash);
/// dist.add("heads", 1);
/// ```

#include "odds/flags.hpp"

#include "odds/entry.hpp"
#include "odds/hash_index.hpp"
#include "odds/odds_bigint.hpp"
#include "odds/odds_float64.hpp"
#include "odds/odds_long_double.hpp"
#include "odds/odds_uint64.hpp"

#include <type_traits>
#include <utility>

namespace odds {

/// Construct an empty `OddsUint64` from a hash hook.
template <class D, class H, class HashFn>
auto make_uint64(HashFn&& hash) {
    using Fn = std::decay_t<HashFn>;
    return OddsUint64<D, H, Fn>{std::forward<HashFn>(hash)};
}

/// Construct an empty `OddsFloat64` from a hash hook.
template <class D, class H, class HashFn>
auto make_float64(HashFn&& hash) {
    using Fn = std::decay_t<HashFn>;
    return OddsFloat64<D, H, Fn>{std::forward<HashFn>(hash)};
}

/// Construct an empty `OddsLongDouble` from a hash hook.
template <class D, class H, class HashFn>
auto make_long_double(HashFn&& hash) {
    using Fn = std::decay_t<HashFn>;
    return OddsLongDouble<D, H, Fn>{std::forward<HashFn>(hash)};
}

/// Construct an empty `OddsBigInt` from a hash hook.
template <class D, class H, class HashFn>
auto make_bigint(HashFn&& hash) {
    using Fn = std::decay_t<HashFn>;
    return OddsBigInt<D, H, Fn>{std::forward<HashFn>(hash)};
}

}  // namespace odds
