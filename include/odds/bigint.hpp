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

inline void shift_left_bits(BigInt& value, std::size_t bits) {
    while (bits >= 64) {
        value.limbs.insert(value.limbs.begin(), 0);
        bits -= 64;
    }
    for (std::size_t i = 0; i < bits; ++i) {
        shift_left_one(value);
    }
}

inline void shift_right_bits(BigInt& value, std::size_t bits) {
    while (bits >= 64 && !value.limbs.empty()) {
        value.limbs.erase(value.limbs.begin());
        bits -= 64;
    }
    while (bits-- > 0) {
        std::uint64_t carry = 0;
        for (std::size_t i = value.limbs.size(); i-- > 0;) {
            const std::uint64_t next = value.limbs[i] << 63;
            value.limbs[i] = (value.limbs[i] >> 1) | carry;
            carry = next;
        }
        while (!value.limbs.empty() && value.limbs.back() == 0) {
            value.limbs.pop_back();
        }
    }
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

inline double bigint_top_mantissa_as_double(const BigInt& value, std::size_t mantissa_bits) {
    const std::size_t bits = bit_length(value);
    if (bits == 0) {
        return 0.0;
    }
    if (bits <= mantissa_bits) {
        std::uint64_t small = 0;
        if (value.to_uint64(small)) {
            return static_cast<double>(small);
        }
        return bigint_to_double(value);
    }
    const std::size_t drop = bits - mantissa_bits;
    BigInt top = value;
    shift_right_bits(top, drop);
    std::uint64_t small = 0;
    if (!top.to_uint64(small)) {
        return bigint_to_double(top);
    }
    return std::ldexp(static_cast<double>(small), static_cast<int>(drop));
}

inline double bigint_quotient_as_double(const BigInt& quot) {
    if (quot.is_zero()) {
        return 0.0;
    }
    const std::size_t bits = bit_length(quot);
    if (bits > 1024) {
        return std::numeric_limits<double>::infinity();
    }
    return bigint_top_mantissa_as_double(quot, 53);
}

inline double bigint_fraction_as_double(const BigInt& rem, const BigInt& den) {
    const std::size_t rem_bits = bit_length(rem);
    const std::size_t den_bits = bit_length(den);
    const std::size_t shift =
        (den_bits > rem_bits ? den_bits - rem_bits : 0) + 53;
    BigInt scaled = rem;
    shift_left_bits(scaled, shift);
    const BigInt frac = scaled / den;
    return std::ldexp(bigint_top_mantissa_as_double(frac, 53),
                      -static_cast<int>(shift));
}

}  // namespace detail

/// Exact unsigned ratio `numerator / denominator` as `double`, scaling before any
/// lossy conversion of the full operands. `denominator` must be non-zero. Returns
/// NaN when `denominator` is zero, 0 when `numerator` is zero, and infinity when
/// the ratio exceeds the finite range of `double`.
inline double bigint_ratio_as_double(const BigInt& numerator, const BigInt& denominator) {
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
    BigInt quot;
    BigInt rem;
    divmod(numerator, denominator, quot, rem);
    double out = detail::bigint_quotient_as_double(quot);
    if (!rem.is_zero()) {
        out += detail::bigint_fraction_as_double(rem, denominator);
    }
    return out;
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
