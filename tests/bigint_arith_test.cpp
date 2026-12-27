#include "odds/bigint.hpp"
#include "uint64_test_support.hpp"

#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>
#include <string>
#include <vector>

namespace {

odds::BigInt pow2(std::size_t exponent) {
    odds::BigInt value;
    odds::set_bit(value, exponent);
    return value;
}

void test_construct_and_query() {
    const odds::BigInt zero;
    expect(zero.is_zero() && !zero.is_one(), "default BigInt is zero");
    const odds::BigInt one{1};
    expect(one.is_one() && !one.is_zero(), "BigInt{1} is one");
    const odds::BigInt n{42};
    std::uint64_t out = 0;
    expect(n.to_uint64(out) && out == 42, "small value fits uint64");
    expect(zero.to_uint64(out) && out == 0, "zero fits uint64");

    odds::BigInt wide{1};
    wide *= std::uint64_t{1} << 63;
    wide *= 4;
    expect(!wide.to_uint64(out), "2^65 does not fit uint64");
}

void test_add_sub_mul() {
    odds::BigInt a{std::numeric_limits<std::uint64_t>::max()};
    a += odds::BigInt{1};
    expect(odds::bigint_string(a) == "18446744073709551616", "add carries into next limb");

    odds::BigInt b = a;
    b -= odds::BigInt{1};
    std::uint64_t out = 0;
    expect(b.to_uint64(out) && out == std::numeric_limits<std::uint64_t>::max(),
           "subtract undoes carry");

    odds::BigInt c{3};
    c *= std::uint64_t{0};
    expect(c.is_zero(), "multiply by zero clears");
    odds::BigInt d{7};
    d *= std::uint64_t{1};
    expect(d == odds::BigInt{7}, "multiply by one is identity");
    odds::BigInt e{std::numeric_limits<std::uint64_t>::max()};
    e *= 2;
    expect(odds::bigint_string(e) == "36893488147419103230", "uint64 multiply grows limbs");
}

void test_multiply_and_ops() {
    const odds::BigInt left{1ull << 32};
    const odds::BigInt right{1ull << 32};
    odds::BigInt product = odds::multiply(left, right);
    expect(odds::bigint_string(product) == "18446744073709551616", "BigInt multiply 2^32 * 2^32");

    odds::BigInt acc{5};
    acc *= odds::BigInt{6};
    expect(acc == odds::BigInt{30}, "operator*= BigInt");
    expect((odds::BigInt{5} * odds::BigInt{6}) == odds::BigInt{30}, "operator* BigInt");
    expect((odds::BigInt{5} * std::uint64_t{6}) == odds::BigInt{30}, "operator* uint64");
    expect((odds::BigInt{5} + odds::BigInt{6}) == odds::BigInt{11}, "operator+");
    expect((odds::BigInt{11} - odds::BigInt{6}) == odds::BigInt{5}, "operator-");
    expect(odds::multiply(odds::BigInt{}, odds::BigInt{9}).is_zero(), "multiply by zero BigInt");
}

void test_compare() {
    expect(odds::BigInt{1} < odds::BigInt{2}, "less same limb");
    expect(odds::BigInt{2} > odds::BigInt{1}, "greater");
    expect(odds::BigInt{2} >= odds::BigInt{2} && odds::BigInt{2} <= odds::BigInt{2}, "equal bounds");
    expect(odds::BigInt{2} != odds::BigInt{3}, "not equal");
    odds::BigInt wide{1};
    wide *= std::uint64_t{1} << 63;
    wide *= 2;
    expect(odds::BigInt{std::numeric_limits<std::uint64_t>::max()} < wide, "fewer limbs is smaller");
}

void test_div_mod_gcd() {
    odds::BigInt quot;
    odds::BigInt rem;
    odds::divmod(odds::BigInt{20}, odds::BigInt{6}, quot, rem);
    expect(quot == odds::BigInt{3} && rem == odds::BigInt{2}, "divmod 20 / 6");
    odds::divmod(odds::BigInt{5}, odds::BigInt{9}, quot, rem);
    expect(quot.is_zero() && rem == odds::BigInt{5}, "divmod smaller numerator");
    odds::divmod(odds::BigInt{5}, odds::BigInt{}, quot, rem);
    expect(quot.is_zero() && rem == odds::BigInt{5}, "divmod zero divisor leaves remainder");

    expect((odds::BigInt{20} / odds::BigInt{6}) == odds::BigInt{3}, "operator/");
    expect((odds::BigInt{20} % odds::BigInt{6}) == odds::BigInt{2}, "operator%");
    odds::BigInt n{20};
    n /= odds::BigInt{6};
    expect(n == odds::BigInt{3}, "operator/=");
    expect(odds::gcd_bigint(odds::BigInt{48}, odds::BigInt{18}) == odds::BigInt{6}, "gcd");
    expect(odds::gcd_bigint(odds::BigInt{7}, odds::BigInt{}) == odds::BigInt{7}, "gcd with zero");
}

void test_bits_and_shift() {
    expect(odds::bit_length(odds::BigInt{}) == 0, "zero bit length");
    expect(odds::bit_length(odds::BigInt{1}) == 1, "one bit length");
    expect(odds::bit_length(odds::BigInt{8}) == 4, "eight bit length");
    expect(odds::bit_at(odds::BigInt{8}, 3) && !odds::bit_at(odds::BigInt{8}, 0), "bit_at");
    expect(!odds::bit_at(odds::BigInt{1}, 64), "bit_at past limbs");

    odds::BigInt bits;
    odds::set_bit(bits, 0);
    odds::set_bit(bits, 64);
    expect(odds::bit_at(bits, 0) && odds::bit_at(bits, 64), "set_bit grows limbs");

    odds::BigInt shifted{1};
    odds::shift_left_one(shifted);
    expect(shifted == odds::BigInt{2}, "shift left one");
    odds::BigInt high{std::uint64_t{1} << 63};
    odds::shift_left_one(high);
    expect(high.limbs.size() == 2 && high.limbs[0] == 0 && high.limbs[1] == 1,
           "shift carries into next limb");
}

void test_product_range_and_string() {
    const std::vector<odds::BigInt> factors{odds::BigInt{2}, odds::BigInt{3}, odds::BigInt{4}};
    expect(odds::product_range(factors, 0, 0) == odds::BigInt{1}, "empty product is 1");
    expect(odds::product_range(factors, 0, 3) == odds::BigInt{24}, "product of range");
    expect(odds::product_range(factors, 1, 3) == odds::BigInt{12}, "product of slice");

    expect(odds::bigint_string(odds::BigInt{}) == "0", "zero string");
    expect(odds::bigint_string(odds::BigInt{12345}) == "12345", "decimal string");
    std::ostringstream out;
    out << odds::BigInt{99};
    expect(out.str() == "99", "ostream uses bigint_string");
    expect(odds::bigint_to_double(odds::BigInt{7}) == 7.0, "small bigint to double");
}

void test_ratio_as_double() {
    expect(odds::bigint_ratio_as_double(odds::BigInt{}, odds::BigInt{9}) == 0.0,
           "ratio zero numerator");
    expect(std::isnan(odds::bigint_ratio_as_double(odds::BigInt{1}, odds::BigInt{})),
           "ratio zero denominator is NaN");
    expect(odds::bigint_ratio_as_double(odds::BigInt{1}, odds::BigInt{4}) == 0.25,
           "small ratio");

    odds::BigInt huge;
    odds::set_bit(huge, 2500);
    const odds::BigInt quarter = huge;
    odds::BigInt total = huge;
    total += huge;
    total += huge;
    total += huge;
    expect(odds::bigint_ratio_as_double(huge, huge) == 1.0, "equal huge ratio is 1");
    expect(odds::bigint_ratio_as_double(quarter, total) == 0.25, "quarter of huge total");

    odds::BigInt wide_den = pow2(100);
    expect(odds::bigint_ratio_as_double(odds::BigInt{3}, wide_den) == std::ldexp(3.0, -100),
           "3 / 2^100 exact");

    const odds::BigInt two53p1 = pow2(53) + odds::BigInt{1};
    expect(odds::bigint_ratio_as_double(two53p1, odds::BigInt{3}) == 3002399751580331.0,
           "(2^53+1)/3 exact");

    const odds::BigInt pow80 = pow2(80);
    odds::BigInt tie_num = pow80;
    tie_num += pow2(27);
    expect(odds::bigint_ratio_as_double(tie_num, odds::BigInt{1}) == std::ldexp(1.0, 80),
           "ties to even at 2^80");
    odds::BigInt up_num = tie_num;
    up_num += odds::BigInt{1};
    expect(odds::bigint_ratio_as_double(up_num, odds::BigInt{1}) ==
               std::nextafter(std::ldexp(1.0, 80), std::numeric_limits<double>::infinity()),
           "round up to nextafter 2^80");

    odds::BigInt near_max = pow2(1024);
    near_max -= pow2(971);
    near_max += pow2(970);
    near_max -= odds::BigInt{1};
    expect(odds::bigint_ratio_as_double(near_max, odds::BigInt{1}) ==
               std::numeric_limits<double>::max(),
           "DBL_MAX + 2^970 - 1 rounds to max");
    odds::BigInt midpoint = near_max;
    midpoint += pow2(969);
    expect(std::isinf(odds::bigint_ratio_as_double(midpoint, odds::BigInt{1})),
           "overflow midpoint rounds to infinity");

    odds::BigInt tiny_den = pow2(1075);
    tiny_den += odds::BigInt{3};
    expect(odds::bigint_ratio_as_double(odds::BigInt{3}, tiny_den) ==
               std::numeric_limits<double>::denorm_min(),
           "3/(2^1075+3) is denorm_min");

    odds::BigInt pow100 = pow2(100);
    odds::BigInt near_one_num = pow100;
    near_one_num -= odds::BigInt{1};
    expect(odds::bigint_ratio_as_double(near_one_num, pow100) == 1.0,
           "(2^100-1)/2^100 rounds to 1");
}

}  // namespace

int main() {
    test_construct_and_query();
    test_add_sub_mul();
    test_multiply_and_ops();
    test_compare();
    test_div_mod_gcd();
    test_bits_and_shift();
    test_product_range_and_string();
    test_ratio_as_double();
    return finish_tests("bigint arith tests");
}