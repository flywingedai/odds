#pragma once

#include <sstream>
#include <string>
#include <type_traits>
#include <utility>

namespace odds {

/// `CopyFn` clones a stored payload on insert, on copy, whenever a stored
/// payload is duplicated, and before each combine hook call. It must be safe
/// to apply to data already stored through `CopyFn`: the result must stay
/// equivalent to the stored value. Pointer payloads should detach. A transform
/// such as `s + "!"` is not a valid `CopyFn`.
///
/// Default copy hook: returns `data` unchanged.
struct IdentityCopy {
    template <class D>
    constexpr D operator()(const D& data) const {
        return data;
    }
};

/// Identity hash for distributions whose payload is also the key.
struct IdentityHash {
    template <class D>
    constexpr D operator()(const D& data) const {
        return data;
    }
};

/// Default display hook. Uses `operator<<` when available.
struct DefaultDisplay {
    template <class D>
    std::string operator()(const D& data) const {
        if constexpr (requires(std::ostream& os, const D& value) { os << value; }) {
            std::ostringstream out;
            out << data;
            return out.str();
        } else {
            return "?";
        }
    }
};

/// Placeholder for an unset hook. Matching methods fail when the hook is required.
///
/// Combine hooks take `(existing, incoming)` payloads.
/// `ConvolveFn` takes `(Odds*, const Entry&, const Entry&)` and returns child entries.
/// `ConvolveInPlaceFn` takes `(Odds*, const Entry&, const Entry&)` and writes children
/// into the receiver. It may return `void` or `Status`.
struct NoHook {
    static constexpr bool present = false;
};

/// True when `F` is a real hook rather than `NoHook`.
template <class F>
inline constexpr bool hook_present_v = !std::is_same_v<std::decay_t<F>, NoHook>;

}  // namespace odds
