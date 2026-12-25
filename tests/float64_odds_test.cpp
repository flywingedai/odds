#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cmath>
#include <limits>
#include <string>
#include <vector>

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

void test_scale_zero_and_one() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2.0).ok() && o.add("b", 3.0).ok(), "seed float scale");
    expect(o.scale(1.0).ok(), "float scale(1) succeeds");
    expect(o.size() == 2 && o.total() == 5.0 && o.find("a")->weight == 2.0 &&
               o.find("b")->weight == 3.0,
           "float scale(1) leaves entries unchanged");
    expect(o.scale(0.0).ok(), "float scale(0) succeeds");
    expect(o.size() == 0 && o.total() == 0.0 && o.entries().empty(), "float scale(0) clears");
    expect(!o.sample().has_value(), "float scale(0) sample is empty");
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

void test_convolve_in_place() {
    using Entry = StringOdds::Entry;
    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        return self->add(a.data + b.data, 1.0);
    };
    using HookOdds =
        odds::OddsFloat64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                          odds::NoHook, odds::NoHook, odds::NoHook, decltype(hook)>;

    HookOdds left{identity_hash, {}, {}, {}, {}, hook};
    HookOdds right{identity_hash, {}, {}, {}, {}, hook};
    expect(left.add("H", 1.0).ok() && right.add("H", 1.0).ok(), "seed in-place convolution");
    expect(left.convolve_in_place(right).ok(), "in-place convolution succeeds");
    expect(left.size() == 1 && left.find("HH") != nullptr && left.find("H") == nullptr,
           "original keys are gone after in-place convolution");

    HookOdds fold{identity_hash, {}, {}, {}, {}, hook};
    HookOdds first{identity_hash, {}, {}, {}, {}, hook};
    HookOdds second{identity_hash, {}, {}, {}, {}, hook};
    expect(fold.add("A", 1.0).ok() && first.add("B", 1.0).ok() && second.add("C", 1.0).ok(),
           "seed left fold");
    expect(fold.convolve_in_place(first, second).ok(), "left fold of two operands");
    expect(fold.size() == 1 && fold.find("ABC") != nullptr && fold.find("AB") == nullptr,
           "left fold uses the previous convolution result");

    StringOdds missing{identity_hash};
    expect(missing.add("H", 1.0).ok(), "seed missing hook");
    const auto missing_status = missing.convolve_in_place(missing.copy());
    expect(!missing_status.ok() && missing_status.error == odds::Error::nil_convolve_in_place,
           "missing hook returns nil_convolve_in_place");
    expect(missing.size() == 1 && missing.find("H") != nullptr, "missing hook leaves state");

    const auto empty_status = left.convolve_in_place();
    expect(!empty_status.ok() && empty_status.error == odds::Error::empty_operands,
           "empty operands returns empty_operands");

    auto fail_hook = [](auto* self, const Entry&, const Entry&) { return self->add("bad", -1.0); };
    odds::OddsFloat64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                      odds::NoHook, odds::NoHook, odds::NoHook, decltype(fail_hook)>
        failing{identity_hash, {}, {}, {}, {}, fail_hook};
    expect(failing.add("H", 1.0).ok(), "seed failed mutation");
    auto operand = failing.as_reference();
    expect(operand.add("H", 1.0).ok(), "seed failed mutation operand");
    const auto fail_status = failing.convolve_in_place(operand);
    expect(!fail_status.ok() && fail_status.error == odds::Error::negative_weight,
           "failed hook write fails the call");
    expect(failing.size() == 1 && failing.find("H") != nullptr && failing.total() == 1.0,
           "failed mutation leaves original state");
}

}  // namespace

int main() {
    test_add_and_reject();
    test_scale_zero_and_one();
    test_normalize_and_add_odds();
    test_convolve_and_sample();
    test_convolve_in_place();
    return finish_tests("float64_odds_test");
}
