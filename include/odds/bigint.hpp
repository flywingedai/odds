#pragma once

#include "odds/uint128.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace odds {

/// Arbitrary-precision unsigned integer used for convolution scale factors
/// and the bigint weight backend.
class BigInt {
public:
    BigInt() = default;

    explicit BigInt(std::uint64_t value) {
        if (value != 0) {
            limbs.push_back(value);
        }
    }

    bool is_zero() const { return limbs.empty(); }

    bool is_one() const { return limbs.size() == 1 && limbs[0] == 1; }

    /// True when the value fits in `uint64` and writes it to `out`.
    bool to_uint64(std::uint64_t& out) const {
        if (limbs.empty()) {
            out = 0;
            return true;
        }
        if (limbs.size() != 1) {
            return false;
        }
        out = limbs[0];
        return true;
    }

    BigInt& operator*=(std::uint64_t factor) {
        if (factor == 0 || is_zero()) {
            limbs.clear();
            return *this;
        }
        if (factor == 1) {
            return *this;
        }
        UInt128 carry = 0;
        for (std::uint64_t& limb : limbs) {
            const UInt128 product =
                static_cast<UInt128>(limb) * factor + carry;
            limb = static_cast<std::uint64_t>(product);
            carry = product >> 64;
        }
        if (carry != 0) {
            limbs.push_back(static_cast<std::uint64_t>(carry));
        }
        return *this;
    }

    BigInt& operator+=(const BigInt& other) {
        const std::size_t n = other.limbs.size();
        if (limbs.size() < n) {
            limbs.resize(n, 0);
        }
        UInt128 carry = 0;
        for (std::size_t i = 0; i < limbs.size(); ++i) {
            const UInt128 sum =
                static_cast<UInt128>(limbs[i]) + carry +
                (i < n ? other.limbs[i] : 0);
            limbs[i] = static_cast<std::uint64_t>(sum);
            carry = sum >> 64;
        }
        if (carry != 0) {
            limbs.push_back(static_cast<std::uint64_t>(carry));
        }
        return *this;
    }

    /// Subtract `other`. `*this` must be greater than or equal to `other`.
    BigInt& operator-=(const BigInt& other) {
        UInt128 borrow = 0;
        for (std::size_t i = 0; i < limbs.size(); ++i) {
            const UInt128 right =
                (i < other.limbs.size() ? other.limbs[i] : 0) + borrow;
            if (limbs[i] >= right) {
                limbs[i] -= static_cast<std::uint64_t>(right);
                borrow = 0;
            } else {
                limbs[i] = static_cast<std::uint64_t>(
                    (static_cast<UInt128>(1) << 64) + limbs[i] - right);
                borrow = 1;
            }
        }
        trim();
        return *this;
    }

    friend BigInt operator*(BigInt left, std::uint64_t factor) {
        left *= factor;
        return left;
    }

    friend BigInt operator+(BigInt left, const BigInt& right) {
        left += right;
        return left;
    }

    friend BigInt operator-(BigInt left, const BigInt& right) {
        left -= right;
        return left;
    }

    friend bool operator==(const BigInt& left, const BigInt& right) {
        return left.limbs == right.limbs;
    }

    friend bool operator!=(const BigInt& left, const BigInt& right) {
        return !(left == right);
    }

    friend bool operator<(const BigInt& left, const BigInt& right) {
        if (left.limbs.size() != right.limbs.size()) {
            return left.limbs.size() < right.limbs.size();
        }
        for (std::size_t i = left.limbs.size(); i-- > 0;) {
            if (left.limbs[i] != right.limbs[i]) {
                return left.limbs[i] < right.limbs[i];
            }
        }
        return false;
    }

    friend bool operator>(const BigInt& left, const BigInt& right) { return right < left; }
    friend bool operator<=(const BigInt& left, const BigInt& right) { return !(right < left); }
    friend bool operator>=(const BigInt& left, const BigInt& right) { return !(left < right); }

    std::vector<std::uint64_t> limbs;

private:
    void trim() {
        while (!limbs.empty() && limbs.back() == 0) {
            limbs.pop_back();
        }
    }
};

inline BigInt multiply(const BigInt& a, const BigInt& b) {
    if (a.is_zero() || b.is_zero()) {
        return BigInt{};
    }
    BigInt out;
    out.limbs.assign(a.limbs.size() + b.limbs.size(), 0);
    for (std::size_t i = 0; i < a.limbs.size(); ++i) {
        UInt128 carry = 0;
        for (std::size_t j = 0; j < b.limbs.size(); ++j) {
            const UInt128 cur =
                static_cast<UInt128>(out.limbs[i + j]) +
                static_cast<UInt128>(a.limbs[i]) * b.limbs[j] + carry;
            out.limbs[i + j] = static_cast<std::uint64_t>(cur);
            carry = cur >> 64;
        }
        std::size_t k = i + b.limbs.size();
        while (carry != 0) {
            if (k == out.limbs.size()) {
                out.limbs.push_back(0);
            }
            const UInt128 cur =
                static_cast<UInt128>(out.limbs[k]) + carry;
            out.limbs[k] = static_cast<std::uint64_t>(cur);
            carry = cur >> 64;
            ++k;
        }
    }
    while (!out.limbs.empty() && out.limbs.back() == 0) {
        out.limbs.pop_back();
    }
    return out;
}

inline BigInt& operator*=(BigInt& left, const BigInt& right) {
    left = multiply(left, right);
    return left;
}

inline BigInt operator*(BigInt left, const BigInt& right) {
    return multiply(left, right);
}

/// Product of `factors[begin, end)`. Empty range is 1.
inline BigInt product_range(const std::vector<BigInt>& factors, std::size_t begin,
                            std::size_t end) {
    BigInt product{1};
    for (std::size_t i = begin; i < end; ++i) {
        product = multiply(product, factors[i]);
    }
    return product;
}

inline std::size_t bit_length(const BigInt& value) {
    if (value.is_zero()) {
        return 0;
    }
    std::size_t bits = (value.limbs.size() - 1) * 64;
    std::uint64_t top = value.limbs.back();
    while (top != 0) {
        ++bits;
        top >>= 1;
    }
    return bits;
}

inline bool bit_at(const BigInt& value, std::size_t index) {
    const std::size_t limb = index / 64;
    if (limb >= value.limbs.size()) {
        return false;
    }
    return ((value.limbs[limb] >> (index % 64)) & 1u) != 0;
}

inline void set_bit(BigInt& value, std::size_t index) {
    const std::size_t limb = index / 64;
    if (value.limbs.size() <= limb) {
        value.limbs.resize(limb + 1, 0);
    }
    value.limbs[limb] |= (std::uint64_t{1} << (index % 64));
}

inline BigInt& shift_left_one(BigInt& value) {
    std::uint64_t carry = 0;
    for (std::uint64_t& limb : value.limbs) {
        const std::uint64_t next = limb >> 63;
        limb = (limb << 1) | carry;
        carry = next;
    }
    if (carry != 0) {
        value.limbs.push_back(carry);
    }
    return value;
}

/// Divide `num` by `den`. `den` must be non-zero.
inline void divmod(const BigInt& num, const BigInt& den, BigInt& quot, BigInt& rem) {
    quot = BigInt{};
    rem = BigInt{};
    if (den.is_zero() || num < den) {
        rem = num;
        return;
    }
    const std::size_t bits = bit_length(num);
    for (std::size_t i = bits; i-- > 0;) {
        shift_left_one(rem);
        if (bit_at(num, i)) {
            if (rem.limbs.empty()) {
                rem.limbs.push_back(1);
            } else {
                rem.limbs[0] |= 1u;
            }
        }
        if (rem >= den) {
            rem -= den;
            set_bit(quot, i);
        }
    }
}

inline BigInt operator/(BigInt left, const BigInt& right) {
    BigInt quot;
    BigInt rem;
    divmod(left, right, quot, rem);
    return quot;
}

inline BigInt operator%(BigInt left, const BigInt& right) {
    BigInt quot;
    BigInt rem;
    divmod(left, right, quot, rem);
    return rem;
}

inline BigInt& operator/=(BigInt& left, const BigInt& right) {
    left = left / right;
    return left;
}

inline BigInt gcd_bigint(BigInt a, BigInt b) {
    while (!b.is_zero()) {
        BigInt rem = a % b;
        a = std::move(b);
        b = std::move(rem);
    }
    return a;
}

/// Convert to `double`. Large values may overflow to infinity.
inline double bigint_to_double(const BigInt& value) {
    double out = 0.0;
    for (std::size_t i = value.limbs.size(); i-- > 0;) {
        out = out * 18446744073709551616.0 + static_cast<double>(value.limbs[i]);
    }
    return out;
}

namespace detail {

constexpr int kDoubleMantissaBits = 53;
constexpr int kDoubleMinExponent = -1074;
constexpr int kDoubleMaxExponent = 1024;

inline int signed_bit_length_diff(const BigInt& numerator, const BigInt& denominator) {
    const std::size_t num_bits = bit_length(numerator);
    const std::size_t den_bits = bit_length(denominator);
    if (num_bits >= den_bits) {
        const std::size_t delta = num_bits - den_bits;
        return delta > static_cast<std::size_t>(kDoubleMaxExponent) ? kDoubleMaxExponent
                                                                    : static_cast<int>(delta);
    }
    const std::size_t delta = den_bits - num_bits;
    return delta > static_cast<std::size_t>(kDoubleMaxExponent) ? -kDoubleMaxExponent
                                                                : -static_cast<int>(delta);
}

inline void bigint_shift_left(BigInt& value, std::size_t bits) {
    if (bits == 0 || value.is_zero()) {
        return;
    }
    const std::size_t whole_limbs = bits / 64;
    const std::size_t rem_bits = bits % 64;
    if (whole_limbs > 0) {
        value.limbs.insert(value.limbs.begin(), whole_limbs, 0);
    }
    if (rem_bits == 0) {
        return;
    }
    std::uint64_t carry = 0;
    for (std::uint64_t& limb : value.limbs) {
        const std::uint64_t next_carry = limb >> (64 - rem_bits);
        limb = (limb << rem_bits) | carry;
        carry = next_carry;
    }
    if (carry != 0) {
        value.limbs.push_back(carry);
    }
}

inline void bigint_shift_right(BigInt& value, std::size_t bits) {
    if (bits == 0 || value.is_zero()) {
        return;
    }
    const std::size_t whole_limbs = bits / 64;
    const std::size_t rem_bits = bits % 64;
    if (whole_limbs >= value.limbs.size()) {
        value.limbs.clear();
        return;
    }
    if (whole_limbs > 0) {
        value.limbs.erase(value.limbs.begin(),
                          value.limbs.begin() + static_cast<std::ptrdiff_t>(whole_limbs));
    }
    if (rem_bits == 0) {
        while (!value.limbs.empty() && value.limbs.back() == 0) {
            value.limbs.pop_back();
        }
        return;
    }
    std::uint64_t carry = 0;
    for (std::size_t i = value.limbs.size(); i-- > 0;) {
        const std::uint64_t limb = value.limbs[i];
        value.limbs[i] = (limb >> rem_bits) | (carry << (64 - rem_bits));
        carry = limb & ((std::uint64_t{1} << rem_bits) - 1);
    }
    while (!value.limbs.empty() && value.limbs.back() == 0) {
        value.limbs.pop_back();
    }
}

inline bool bigint_sticky_low_bits(const BigInt& value, std::size_t bits) {
    if (bits == 0 || value.is_zero()) {
        return false;
    }
    const std::size_t whole_limbs = bits / 64;
    const std::size_t rem_bits = bits % 64;
    if (whole_limbs >= value.limbs.size()) {
        return !value.is_zero();
    }
    if (rem_bits > 0) {
        for (std::size_t i = 0; i < whole_limbs; ++i) {
            if (value.limbs[i] != 0) {
                return true;
            }
        }
        return (value.limbs[whole_limbs] & ((std::uint64_t{1} << rem_bits) - 1)) != 0;
    }
    for (std::size_t i = 0; i < whole_limbs; ++i) {
        if (value.limbs[i] != 0) {
            return true;
        }
    }
    return false;
}

inline int compare_to_den_scaled(const BigInt& numerator, const BigInt& denominator,
                                 int exponent_diff) {
    if (exponent_diff >= 0) {
        BigInt scaled_denominator = denominator;
        bigint_shift_left(scaled_denominator, static_cast<std::size_t>(exponent_diff));
        if (numerator < scaled_denominator) {
            return -1;
        }
        if (numerator > scaled_denominator) {
            return 1;
        }
        return 0;
    }
    BigInt scaled_numerator = numerator;
    bigint_shift_right(scaled_numerator, static_cast<std::size_t>(-exponent_diff));
    if (scaled_numerator < denominator) {
        return -1;
    }
    if (scaled_numerator > denominator) {
        return 1;
    }
    return 0;
}

inline double bigint_ratio_round_to_double(const BigInt& numerator,
                                             const BigInt& denominator) {
    if (denominator.is_zero()) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    if (numerator.is_zero()) {
        return 0.0;
    }
    if (numerator == denominator) {
        return 1.0;
    }

    std::uint64_t num_small = 0;
    std::uint64_t den_small = 0;
    if (numerator.to_uint64(num_small) && denominator.to_uint64(den_small)) {
        return static_cast<double>(num_small) / static_cast<double>(den_small);
    }

    int exponent_diff = signed_bit_length_diff(numerator, denominator);
    const int compared = compare_to_den_scaled(numerator, denominator, exponent_diff);
    if (compared < 0) {
        --exponent_diff;
    } else if (compared > 0) {
        ++exponent_diff;
    }

    const long long scale_shift =
        static_cast<long long>(kDoubleMantissaBits + 1) -
        static_cast<long long>(exponent_diff);

    BigInt quotient;
    BigInt remainder;
    const BigInt* round_denominator = &denominator;
    BigInt scaled_denominator;

    if (scale_shift >= 0) {
        const std::size_t shift = static_cast<std::size_t>(scale_shift);
        BigInt scaled_numerator = numerator;
        bigint_shift_left(scaled_numerator, shift);
        divmod(scaled_numerator, denominator, quotient, remainder);
    } else {
        const std::size_t shift = static_cast<std::size_t>(-scale_shift);
        scaled_denominator = denominator;
        bigint_shift_left(scaled_denominator, shift);
        round_denominator = &scaled_denominator;
        divmod(numerator, scaled_denominator, quotient, remainder);
    }

    int exp_adjust = 0;
    bool sticky = false;
    while (bit_length(quotient) > static_cast<std::size_t>(kDoubleMantissaBits + 1)) {
        sticky = sticky || bigint_sticky_low_bits(quotient, 1);
        bigint_shift_right(quotient, 1);
        ++exp_adjust;
    }

    if (quotient.is_zero()) {
        return sticky ? std::ldexp(1.0, kDoubleMinExponent) : 0.0;
    }

    std::uint64_t significand = 0;
    if (!quotient.to_uint64(significand)) {
        return std::numeric_limits<double>::infinity();
    }

    if (!remainder.is_zero()) {
        BigInt twice_remainder = remainder;
        twice_remainder += remainder;
        if (twice_remainder > *round_denominator) {
            ++significand;
        } else if (twice_remainder == *round_denominator &&
                   ((significand & 1) != 0 || sticky)) {
            ++significand;
        }
    } else if (sticky && (significand & 1) != 0) {
        ++significand;
    }

    if (significand >= (std::uint64_t{1} << (kDoubleMantissaBits + 1))) {
        significand >>= 1;
        ++exp_adjust;
    }

    const int exponent = -static_cast<int>(scale_shift) + exp_adjust;
    return std::ldexp(static_cast<double>(significand), exponent);
}

}  // namespace detail

/// Unsigned ratio `numerator / denominator` rounded to the nearest `double`, ties to even.
/// `denominator` must be non-zero. Returns NaN when `denominator` is zero and 0 when
/// `numerator` is zero. Very large ratios may round to the largest finite `double` or
/// infinity; very small positive ratios may round to a subnormal or 0.
inline double bigint_ratio_as_double(const BigInt& numerator, const BigInt& denominator) {
    return detail::bigint_ratio_round_to_double(numerator, denominator);
}

inline std::string bigint_string(BigInt value);

inline std::ostream& operator<<(std::ostream& out, const BigInt& value) {
    return out << bigint_string(value);
}

inline std::string bigint_string(BigInt value) {
    if (value.is_zero()) {
        return "0";
    }
    std::string digits;
    const BigInt ten{10};
    while (!value.is_zero()) {
        BigInt quot;
        BigInt rem;
        divmod(value, ten, quot, rem);
        std::uint64_t digit = 0;
        rem.to_uint64(digit);
        digits.push_back(static_cast<char>('0' + digit));
        value = std::move(quot);
    }
    std::reverse(digits.begin(), digits.end());
    return digits;
}

}  // namespace odds
