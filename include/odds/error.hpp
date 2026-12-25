#pragma once

#include "odds/bigint.hpp"

#include <cstdint>

namespace odds {

/// Failure codes for mutating operations. `ok` means success.
enum class Error {
    /// Success.
    ok = 0,
    /// Reserved. Unused: hash is a required constructor argument.
    nil_hash_function,
    /// Reserved. Unused by the current library.
    nil_entry,
    /// Combine-on-collision was requested and `combine_function` is `NoHook`.
    nil_combine_function,
    /// In-place combine was requested and `combine_in_place` is `NoHook`.
    nil_combine_in_place,
    /// Allocating convolution was requested and `convolve_function` is `NoHook`.
    nil_convolve_function,
    /// In-place convolution was requested and `convolve_in_place_hook` is `NoHook`.
    nil_convolve_in_place,
    /// A `uint64` add, multiply, or conversion overflowed.
    uint64_overflow,
    /// A floating weight or total was NaN or Inf.
    non_finite_float,
    /// A floating weight was negative. `BigInt` mass is unsigned.
    negative_weight,
    /// An operation required a positive injection or removed mass and got 0.
    zero_weight,
    /// A required distribution was empty or had total mass 0.
    zero_total,
    /// `convolve` or `convolve_in_place` was called with no operands.
    empty_operands,
    /// The arguments were otherwise inconsistent.
    invalid_argument,
};

/// Short stable name for `error`.
inline const char* error_string(Error error) {
    switch (error) {
        case Error::ok:
            return "ok";
        case Error::nil_hash_function:
            return "nil_hash_function";
        case Error::nil_entry:
            return "nil_entry";
        case Error::nil_combine_function:
            return "nil_combine_function";
        case Error::nil_combine_in_place:
            return "nil_combine_in_place";
        case Error::nil_convolve_function:
            return "nil_convolve_function";
        case Error::nil_convolve_in_place:
            return "nil_convolve_in_place";
        case Error::uint64_overflow:
            return "uint64_overflow";
        case Error::non_finite_float:
            return "non_finite_float";
        case Error::negative_weight:
            return "negative_weight";
        case Error::zero_weight:
            return "zero_weight";
        case Error::zero_total:
            return "zero_total";
        case Error::empty_operands:
            return "empty_operands";
        case Error::invalid_argument:
            return "invalid_argument";
    }
    return "unknown";
}

/// Result of a mutating call. Failed operations leave the distribution unchanged
/// unless a method documents otherwise.
struct Status {
    Error error = Error::ok;

    /// True when `error == Error::ok`.
    constexpr bool ok() const { return error == Error::ok; }
    constexpr explicit operator bool() const { return ok(); }
};

/// Status plus a `uint64` mass, used by remove-style methods.
struct MassResult {
    Status status{};
    std::uint64_t mass = 0;
};

/// Status plus a `float64` mass, used by remove-style methods.
struct FloatMassResult {
    Status status{};
    double mass = 0.0;
};

/// Status plus a `long double` mass, used by remove-style methods.
struct LongDoubleMassResult {
    Status status{};
    long double mass = 0.0L;
};

/// Status plus a bigint mass, used by remove-style methods.
struct BigIntMassResult {
    Status status{};
    BigInt mass{};
};

}  // namespace odds
