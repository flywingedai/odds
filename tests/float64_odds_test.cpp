#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cmath>
#include <limits>
#include <string>

namespace {

auto identity_hash = [](const std::string& s) { return s; };

using StringOdds = odds::OddsFloat64<std::string, std::string, decltype(identity_hash)>;

double sum_weights(const StringOdds& o) {
    double sum = 0.0;
    for (const auto& entry : o.entries()) {
        sum += entry.weight;
    }
    return sum;
}

void test_add_and_reject() {
    StringOdds o{identity_hash};
    expect(o.add("a", 0.25).ok(), "float add succeeds");
    expect(o.add("a", 0.75).ok(), "float collision add");
    expect(o.total() == 1.0 && sum_weights(o) == 1.0, "float total invariant");
    expect(!o.add("b", -1.0).ok(), "negative weight rejected");
    expect(!o.add("b", std::numeric_limits<double>::infinity()).ok(), "inf rejected");
    expect(!o.add("b", std::numeric_limits<double>::quiet_NaN()).ok(), "nan rejected");
}

void test_normalize_and_add_odds() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2.0).ok() && o.add("b", 2.0).ok(), "seed float odds");
    o.reduce();
    const auto* a = o.find("a");
    const auto* b = o.find("b");
    expect(a != nullptr && b != nullptr && std::abs(a->weight - 1.0) < 1e-12 &&
               std::abs(b->weight - 1.0) < 1e-12,
           "equal weights reduce to 1");
    expect(std::abs(o.total() - 2.0) < 1e-12, "equal-weight reduce keeps total as entry count");

    StringOdds skewed{identity_hash};
    expect(skewed.add("lo", 1.0).ok() && skewed.add("hi", 100.0).ok(), "seed skewed odds");
    skewed.reduce();
    const auto* lo = skewed.find("lo");
    const auto* hi = skewed.find("hi");
    expect(lo != nullptr && hi != nullptr && std::abs(lo->weight * hi->weight - 1.0) < 1e-12,
           "reduce sets geometric mean of extremes to 1");

    StringOdds extra{identity_hash};
    expect(extra.add("c", 1.0).ok() && extra.add("d", 1.0).ok(), "seed injected odds");
    expect(o.add_odds(extra, 1.0).ok(), "add_odds injects mass");
    expect(std::abs(o.total() - 3.0) < 1e-12, "add_odds grows total by injected mass");
}

void test_convolve_and_sample() {
    auto convolve = [](auto*, const StringOdds::Entry& a, const StringOdds::Entry& b) {
        return std::vector<StringOdds::Entry>{
            odds::make_entry_float64<std::string, std::string>(a.data + b.data, a.data + b.data, 1.0)};
    };
    odds::OddsFloat64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                      odds::NoHook, odds::NoHook, decltype(convolve)>
        left{identity_hash, {}, {}, {}, convolve};
    odds::OddsFloat64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                      odds::NoHook, odds::NoHook, decltype(convolve)>
        right{identity_hash, {}, {}, {}, convolve};
    expect(left.add("H", 1.0).ok() && left.add("T", 1.0).ok(), "left coin");
    expect(right.add("H", 1.0).ok() && right.add("T", 1.0).ok(), "right coin");
    expect(left.convolve(right).ok(), "float convolve");
    expect(left.size() == 4, "HH HT TH TT outcomes");
    expect(left.total() > 0.0 && std::isfinite(left.total()), "convolve then reduce");
    const auto drawn = left.sample();
    expect(drawn.has_value(), "float sample returns an entry");
}

}  // namespace

int main() {
    test_add_and_reject();
    test_normalize_and_add_odds();
    test_convolve_and_sample();
    return finish_tests("float64_odds_test");
}
