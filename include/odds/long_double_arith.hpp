#pragma once

#include "odds/error.hpp"

#include <cmath>

namespace odds {

/// Comparison slack for `long double` convolution `localSum` scaling.
inline constexpr long double kLongDoubleEpsilon = 1e-15L;

/// Reject NaN, Inf, and negative mass.
inline Status validate_long_double_weight(long double weight) {
    if (!std::isfinite(weight)) {
        return Status{Error::non_finite_float};
    }
    if (weight < 0.0L) {
        return Status{Error::negative_weight};
    }
    return Status{};
}

inline bool try_add_long_double(long double a, long double b, long double& out) {
    out = a + b;
    return std::isfinite(out);
}

inline bool try_sub_long_double(long double a, long double b, long double& out) {
    out = a - b;
    return std::isfinite(out);
}

inline bool try_mul_long_double(long double a, long double b, long double& out) {
    out = a * b;
    return std::isfinite(out);
}

/// Scale that makes `sqrt(min_weight * max_weight) == 1`. Uses logs so the
/// product of the extremes cannot overflow or underflow first.
inline bool long_double_span_scale(long double min_weight, long double max_weight,
                                   long double& scale) {
    if (!(min_weight > 0.0L) || !(max_weight > 0.0L) || !std::isfinite(min_weight) ||
        !std::isfinite(max_weight)) {
        return false;
    }
    scale = std::exp(-0.5L * (std::log(min_weight) + std::log(max_weight)));
    return std::isfinite(scale) && scale > 0.0L;
}

}  // namespace odds
