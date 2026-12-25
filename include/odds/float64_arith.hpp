#pragma once

#include "odds/error.hpp"

#include <cmath>

namespace odds {

/// Comparison slack for `float64` convolution `localSum` scaling.
inline constexpr double kFloatEpsilon = 1e-12;

/// Reject NaN, Inf, and negative mass.
inline Status validate_float_weight(double weight) {
    if (!std::isfinite(weight)) {
        return Status{Error::non_finite_float};
    }
    if (weight < 0.0) {
        return Status{Error::negative_weight};
    }
    return Status{};
}

inline bool try_add_float64(double a, double b, double& out) {
    out = a + b;
    return std::isfinite(out);
}

inline bool try_sub_float64(double a, double b, double& out) {
    out = a - b;
    return std::isfinite(out);
}

inline bool try_mul_float64(double a, double b, double& out) {
    out = a * b;
    return std::isfinite(out);
}

/// Scale that makes `sqrt(min_weight * max_weight) == 1`. Uses logs so the
/// product of the extremes cannot overflow or underflow first.
inline bool float_span_scale(double min_weight, double max_weight, double& scale) {
    if (!(min_weight > 0.0) || !(max_weight > 0.0) || !std::isfinite(min_weight) ||
        !std::isfinite(max_weight)) {
        return false;
    }
    scale = std::exp(-0.5 * (std::log(min_weight) + std::log(max_weight)));
    return std::isfinite(scale) && scale > 0.0;
}

}  // namespace odds
