#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <limits>
#include <string>

namespace {

auto identity_hash = [](const std::string& s) { return s; };
using StringOdds = odds::OddsLongDouble<std::string, std::string, decltype(identity_hash)>;

void test_add_entry_and_copy() {
    StringOdds o{identity_hash};
    const auto entry = odds::make_entry_long_double<std::string, std::string>("h", "d", 4.0L);
    expect(o.add_entry(entry).ok(), "add entry");
    expect(o.find("h") != nullptr && o.find("h")->data == "d" && o.total() == 4.0L,
           "add entry stores payload");

    int calls = 0;
    auto copy = [&calls](const std::string& s) {
        ++calls;
        return s;
    };
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), decltype(copy)> copied{
        identity_hash, copy};
    expect(copied.add("v", 1.0L).ok() && calls == 1, "insert applies copy hook");
    expect(copied.add_entry(odds::make_entry_long_double<std::string, std::string>("h", "v", 2.0L))
                   .ok() &&
               calls == 2,
           "add_entry applies copy hook");
}

void test_combine_paths() {
    auto combine = [](const std::string& a, const std::string& b) { return a + ":" + b; };
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         decltype(combine)>
        o{identity_hash, {}, combine};
    expect(o.add_combine("k", 1.0L).ok() && o.add_combine("k", 2.0L).ok(), "combine add");
    expect(o.find("k")->data == "k:k" && o.find("k")->weight == 3.0L, "combine merges data");
    expect(o.add_entry_combine(odds::make_entry_long_double<std::string, std::string>("k", "z", 1.0L))
               .ok(),
           "entry combine");
    expect(o.find("k")->data == "k:k:z", "entry combine merges");

    StringOdds missing{identity_hash};
    expect(missing.add("k", 1.0L).ok(), "setup missing combine");
    const auto status = missing.add_combine("k", 1.0L);
    expect(status.error == odds::Error::nil_combine_function, "missing combine hook");
    expect(missing.find("k")->weight == 1.0L, "missing combine leaves weight");
}

void test_combine_in_place_paths() {
    int calls = 0;
    auto combine_in_place = [&calls](const std::string& a, const std::string&) {
        ++calls;
        return a;
    };
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, decltype(combine_in_place)>
        o{identity_hash, {}, {}, combine_in_place};
    expect(o.add_combine_in_place("k", 1.0L).ok() && o.add_combine_in_place("k", 2.0L).ok(),
           "in-place add");
    expect(calls == 1 && o.find("k")->weight == 3.0L, "in-place combine called");
    expect(o.add_entry_combine_in_place(
               odds::make_entry_long_double<std::string, std::string>("k", "q", 1.0L))
               .ok(),
           "entry in-place");
    expect(calls == 2 && o.find("k")->weight == 4.0L, "entry in-place result");

    StringOdds missing{identity_hash};
    expect(missing.add("k", 1.0L).ok(), "setup missing in-place");
    const auto status = missing.add_combine_in_place("k", 1.0L);
    expect(status.error == odds::Error::nil_combine_in_place, "missing in-place hook");
}

void test_invalid_add_leaves_state() {
    StringOdds o{identity_hash};
    expect(o.add("a", 1.0L).ok(), "seed invalid add");
    expect(o.add("b", -1.0L).error == odds::Error::negative_weight, "negative insert");
    expect(o.add("b", std::numeric_limits<long double>::infinity()).error ==
               odds::Error::non_finite_float,
           "inf insert");
    expect(o.add("a", std::numeric_limits<long double>::quiet_NaN()).error ==
               odds::Error::non_finite_float,
           "nan collision");
    expect(o.size() == 1 && o.total() == 1.0L && o.find("a")->weight == 1.0L,
           "invalid add leaves state");

    const long double huge = std::numeric_limits<long double>::max();
    expect(o.add("big", huge).ok(), "near max insert");
    const auto overflow = o.add("more", huge);
    expect(overflow.error == odds::Error::non_finite_float, "non-finite total refused");
    expect(o.find("more") == nullptr, "non-finite total does not insert");
}

void test_make_and_zero_weight() {
    auto o = odds::make_long_double<std::string, std::string>(identity_hash);
    expect(o.add("zero", 0.0L).ok(), "long double add accepts weight 0");
    expect(o.size() == 1 && o.total() == 0.0L && o.find("zero")->weight == 0.0L,
           "zero-weight entry is stored");
}

}  // namespace

int main() {
    test_add_entry_and_copy();
    test_combine_paths();
    test_combine_in_place_paths();
    test_invalid_add_leaves_state();
    test_make_and_zero_weight();
    return finish_tests("long double add tests");
}
