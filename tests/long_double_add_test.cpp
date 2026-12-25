#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <limits>
#include <memory>
#include <string>
#include <vector>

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

void test_combine_clones_pointer_payload() {
    using Payload = std::shared_ptr<std::string>;
    auto collide_hash = [](const Payload&) { return std::string{"k"}; };
    auto copy = [](const Payload& p) { return std::make_shared<std::string>(*p); };
    auto combine = [](Payload existing, Payload incoming) {
        *existing = "mutated-existing";
        *incoming = "mutated-incoming";
        return std::make_shared<std::string>("combined");
    };
    auto combine_in_place = combine;
    using PtrOdds =
        odds::OddsLongDouble<Payload, std::string, decltype(collide_hash), decltype(copy),
                             decltype(combine), decltype(combine_in_place)>;

    PtrOdds combined{collide_hash, copy, combine, combine_in_place};
    auto stored = std::make_shared<std::string>("K");
    expect(combined.add_combine(stored, 1.0L).ok(), "seed mutating combine");
    const auto kept = combined.find("k")->data;
    auto incoming = std::make_shared<std::string>("K");
    expect(combined.add_combine(incoming, 1.0L).ok(), "mutating add_combine");
    expect(*incoming == "K", "add_combine hook write leaves caller payload");
    expect(*stored == "K" && *kept == "K", "add_combine hook write leaves stored payload");
    expect(combined.find("k") != nullptr && *combined.find("k")->data == "combined",
           "add_combine stores hook result");

    PtrOdds inplace{collide_hash, copy, combine, combine_in_place};
    auto inplace_stored = std::make_shared<std::string>("K");
    expect(inplace.add_combine_in_place(inplace_stored, 1.0L).ok(), "seed mutating in-place");
    const auto inplace_kept = inplace.find("k")->data;
    auto inplace_incoming = std::make_shared<std::string>("K");
    expect(inplace.add_combine_in_place(inplace_incoming, 1.0L).ok(),
           "mutating add_combine_in_place");
    expect(*inplace_incoming == "K", "add_combine_in_place hook write leaves caller payload");
    expect(*inplace_stored == "K" && *inplace_kept == "K",
           "add_combine_in_place hook write leaves stored payload");
    expect(inplace.find("k") != nullptr && *inplace.find("k")->data == "combined",
           "add_combine_in_place stores hook result");

    PtrOdds left{collide_hash, copy, combine, combine_in_place};
    PtrOdds right{collide_hash, copy, combine, combine_in_place};
    expect(left.add_combine(std::make_shared<std::string>("K"), 1.0L).ok() &&
               right.add_combine(std::make_shared<std::string>("K"), 1.0L).ok(),
           "seed merge_combine clone");
    const auto left_kept = left.find("k")->data;
    const auto right_kept = right.find("k")->data;
    expect(left.merge_combine(right).ok(), "mutating merge_combine");
    expect(*left_kept == "K" && *right_kept == "K",
           "merge_combine hook write leaves stored payloads");
    expect(*right.find("k")->data == "K", "merge_combine leaves operand payload");
    expect(left.find("k") != nullptr && *left.find("k")->data == "combined",
           "merge_combine stores hook result");

    PtrOdds merge_inplace{collide_hash, copy, combine, combine_in_place};
    PtrOdds merge_operand{collide_hash, copy, combine, combine_in_place};
    expect(merge_inplace.add_combine_in_place(std::make_shared<std::string>("K"), 1.0L).ok() &&
               merge_operand.add_combine_in_place(std::make_shared<std::string>("K"), 1.0L).ok(),
           "seed merge_combine_in_place clone");
    const auto merge_kept = merge_inplace.find("k")->data;
    const auto operand_kept = merge_operand.find("k")->data;
    expect(merge_inplace.merge_combine_in_place(merge_operand).ok(),
           "mutating merge_combine_in_place");
    expect(*merge_kept == "K" && *operand_kept == "K",
           "merge_combine_in_place hook write leaves stored payloads");
    expect(*merge_operand.find("k")->data == "K", "merge_combine_in_place leaves operand payload");
    expect(merge_inplace.find("k") != nullptr && *merge_inplace.find("k")->data == "combined",
           "merge_combine_in_place stores hook result");

    auto parent_hash = [](const Payload& p) { return *p; };
    using ParentOdds =
        odds::OddsLongDouble<Payload, std::string, decltype(parent_hash), decltype(copy),
                             decltype(combine), decltype(combine_in_place)>;
    std::vector<Payload> child_payloads;
    auto fan = [&child_payloads](const ParentOdds& parent, const ParentOdds::Entry&) {
        auto child = parent.as_reference();
        auto payload = std::make_shared<std::string>("K");
        child_payloads.push_back(payload);
        child.add(payload, 1.0L);
        return child;
    };
    ParentOdds extended{parent_hash, copy, combine, combine_in_place};
    expect(extended.add(std::make_shared<std::string>("p0"), 1.0L).ok() &&
               extended.add(std::make_shared<std::string>("p1"), 1.0L).ok(),
           "seed extend_odds combine clone");
    expect(extended.extend_odds(fan, odds::OddsFlags::add_combine).ok(),
           "mutating extend_odds combine");
    expect(child_payloads.size() == 2 && *child_payloads[0] == "K" && *child_payloads[1] == "K",
           "extend_odds combine hook write leaves child payloads");
    expect(extended.find("K") != nullptr && *extended.find("K")->data == "combined",
           "extend_odds combine stores hook result");

    child_payloads.clear();
    ParentOdds extended_inplace{parent_hash, copy, combine, combine_in_place};
    expect(extended_inplace.add(std::make_shared<std::string>("p0"), 1.0L).ok() &&
               extended_inplace.add(std::make_shared<std::string>("p1"), 1.0L).ok(),
           "seed extend_odds in-place clone");
    expect(extended_inplace.extend_odds(fan, odds::OddsFlags::add_combine_in_place).ok(),
           "mutating extend_odds combine_in_place");
    expect(child_payloads.size() == 2 && *child_payloads[0] == "K" && *child_payloads[1] == "K",
           "extend_odds in-place hook write leaves child payloads");
    expect(extended_inplace.find("K") != nullptr && *extended_inplace.find("K")->data == "combined",
           "extend_odds in-place stores hook result");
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
    test_combine_clones_pointer_payload();
    test_invalid_add_leaves_state();
    test_make_and_zero_weight();
    return finish_tests("long double add tests");
}
