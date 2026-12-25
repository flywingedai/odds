#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cmath>
#include <limits>
#include <string>

namespace {

auto identity_hash = [](const std::string& s) { return s; };
using StringOdds = odds::OddsLongDouble<std::string, std::string, decltype(identity_hash)>;
using StringEntry = StringOdds::Entry;

void test_remove_and_replace() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2.0L).ok() && o.add("b", 3.0L).ok() && o.add("c", 5.0L).ok() &&
               o.add("d", 1.0L).ok() && o.add("e", 1.0L).ok() && o.add("f", 1.0L).ok() &&
               o.add("g", 1.0L).ok(),
           "seed remove");
    const auto missing = o.remove_hash("z");
    expect(missing.status.ok() && missing.mass == 0.0L, "missing remove_hash");
    expect(o.remove_data("a").mass == 2.0L && !o.exists_data("a"), "remove_data");
    const auto entry = odds::make_entry_long_double<std::string, std::string>("b", "b", 3.0L);
    expect(o.remove_entry(entry).mass == 3.0L && !o.exists_hash("b"), "remove_entry");

    StringOdds subset{identity_hash};
    expect(subset.add("c", 1.0L).ok(), "subset");
    expect(o.remove_subset(subset).mass == 5.0L && !o.exists_hash("c"), "remove_subset");

    StringOdds replacement{identity_hash};
    expect(replacement.add("x", 1.0L).ok() && replacement.add("y", 1.0L).ok(), "replacement");
    expect(o.replace_data_with_odds("d", replacement).ok() && !o.exists_hash("d"),
           "replace_data_with_odds");
    const auto live = *o.find("e");
    expect(o.replace_entry_with_odds(live, replacement).ok() && !o.exists_hash("e"),
           "replace_entry_with_odds");
    StringOdds odds_subset{identity_hash};
    expect(odds_subset.add("f", 1.0L).ok(), "odds subset");
    expect(o.replace_subset_with_odds(odds_subset, replacement).ok() && !o.exists_hash("f"),
           "replace_subset_with_odds");
    expect(o.replace_hash_with_data("g", "gg").ok() && o.find("gg") != nullptr,
           "replace_hash_with_data");
    expect(o.replace_data_with_data("gg", "hh").ok() && o.find("hh") != nullptr,
           "replace_data_with_data");
    const auto hh = *o.find("hh");
    expect(o.replace_entry_with_data(hh, "ii").ok() && o.find("ii") != nullptr,
           "replace_entry_with_data");
    StringOdds data_subset{identity_hash};
    expect(data_subset.add("x", 1.0L).ok(), "data subset");
    expect(o.replace_subset_with_data(data_subset, "xx").ok() && o.find("xx") != nullptr,
           "replace_subset_with_data");

    const auto before_size = o.size();
    const auto before_total = o.total();
    const auto failed = o.replace_hash_with_data("missing", "q");
    expect(failed.error == odds::Error::zero_weight, "replace missing fails");
    expect(o.size() == before_size && o.total() == before_total, "failed replace leaves state");

    const auto missing_odds = o.replace_hash_with_odds("missing", replacement);
    expect(missing_odds.error == odds::Error::zero_weight, "replace missing key fails");
    expect(o.size() == before_size && o.total() == before_total,
           "failed replace_hash_with_odds leaves state");

    StringOdds zero_key{identity_hash};
    expect(zero_key.add("z", 0.0L).ok() && zero_key.add("k", 1.0L).ok(), "seed zero-mass replace");
    const auto zero_status = zero_key.replace_hash_with_data("z", "q");
    expect(zero_status.error == odds::Error::zero_weight, "replace zero mass fails");
    expect(zero_key.find("z") != nullptr && zero_key.total() == 1.0L,
           "zero-mass replace leaves state");
}

void test_add_odds_and_scale_errors() {
    StringOdds o{identity_hash};
    expect(o.add("a", 4.0L).ok(), "seed add_odds errors");
    StringOdds extra{identity_hash};
    expect(extra.add("x", 2.0L).ok(), "seed other");
    expect(o.add_odds(extra, 0.0L).error == odds::Error::zero_weight, "add_odds zero weight");
    expect(o.add_odds(extra, -1.0L).error == odds::Error::negative_weight, "add_odds negative");
    StringOdds empty{identity_hash};
    expect(o.add_odds(empty, 1.0L).error == odds::Error::zero_total, "add_odds zero total");
    expect(o.size() == 1 && o.total() == 4.0L, "add_odds errors leave state");

    expect(o.scale(-1.0L).error == odds::Error::negative_weight, "scale negative");
    expect(o.scale(std::numeric_limits<long double>::infinity()).error ==
               odds::Error::non_finite_float,
           "scale inf");
    expect(o.size() == 1 && o.find("a")->weight == 4.0L, "invalid scale leaves state");
    expect(o.scale(2.0L).ok() && o.find("a")->weight == 8.0L && o.total() == 8.0L,
           "scale multiplies");

    StringOdds huge{identity_hash};
    expect(huge.add("h", std::numeric_limits<long double>::max()).ok(), "seed scale overflow");
    const auto overflow = huge.scale(2.0L);
    expect(overflow.error == odds::Error::non_finite_float, "scale overflow refused");
    expect(huge.find("h")->weight == std::numeric_limits<long double>::max(),
           "scale overflow leaves state");
}

void test_reduce_merge_extend() {
    StringOdds o{identity_hash};
    expect(o.add("a", 4.0L).ok() && o.add("b", 4.0L).ok() && o.add("c", 4.0L).ok(),
           "seed reduce_parallel");
    o.reduce_parallel(2);
    expect(std::abs(o.find("a")->weight - 1.0L) < 1e-15L, "reduce_parallel normalizes");

    StringOdds left{identity_hash};
    StringOdds right{identity_hash};
    expect(left.add("k", 1.0L).ok() && right.add("k", 2.0L).ok() && right.add("n", 3.0L).ok(),
           "seed merge");
    expect(left.merge(right).ok() && left.find("k")->weight == 3.0L && left.find("n")->weight == 3.0L,
           "merge sums collisions");

    auto combine = [](const std::string& a, const std::string& b) { return a + "+" + b; };
    auto combine_in_place = [](const std::string& a, const std::string&) { return a; };
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         decltype(combine), decltype(combine_in_place)>
        combined{identity_hash, {}, combine, combine_in_place};
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         decltype(combine), decltype(combine_in_place)>
        operand{identity_hash, {}, combine, combine_in_place};
    expect(combined.add("k", 1.0L).ok() && operand.add("k", 2.0L).ok(), "seed merge_combine");
    expect(combined.merge_combine(operand).ok() && combined.find("k")->data == "k+k",
           "merge_combine");
    expect(combined.merge_combine_in_place(operand).ok() && combined.find("k")->weight == 5.0L,
           "merge_combine_in_place");

    StringOdds missing{identity_hash};
    expect(missing.add("k", 1.0L).ok(), "seed missing merge combine");
    StringOdds one{identity_hash};
    expect(one.add("k", 1.0L).ok(), "operand");
    expect(missing.merge_combine(one).error == odds::Error::nil_combine_function,
           "merge_combine missing hook");
    expect(missing.find("k")->weight == 1.0L, "failed merge leaves state");

    StringOdds labels{identity_hash};
    expect(labels.add("aa", 2.0L).ok() && labels.add("ab", 2.0L).ok(), "seed extend");
    expect(labels.extend([](const StringEntry& e) { return e.data.substr(0, 1); }).ok(), "extend");
    expect(labels.size() == 1 && labels.find("a")->weight == 4.0L, "extend merges");
    expect(labels.extend_parallel([](const StringEntry& e) { return e.data; }, 2).ok(),
           "extend_parallel");

    auto fan = [](const StringOdds& parent, const StringEntry& entry) {
        auto child = parent.as_reference();
        child.add(entry.data + "0", 1.0L);
        child.add(entry.data + "1", 1.0L);
        return child;
    };
    StringOdds fanout{identity_hash};
    expect(fanout.add("p", 2.0L).ok() && fanout.extend_odds(fan).ok(), "extend_odds");
    expect(fanout.exists_hash("p0") && fanout.exists_hash("p1"), "extend_odds children");
    StringOdds parallel{identity_hash};
    expect(parallel.add("q", 1.0L).ok() && parallel.add("r", 1.0L).ok(), "seed parallel fan");
    expect(parallel.extend_odds_parallel(fan, odds::OddsFlags::add_default, 2).ok(),
           "extend_odds_parallel");
    expect(parallel.exists_hash("q0") && parallel.exists_hash("r1"), "parallel children");

    auto combine_payload = [](const std::string& a, const std::string& b) { return a + b; };
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         decltype(combine_payload)>
        combined_extend{identity_hash, {}, combine_payload};
    expect(combined_extend.add("s", 1.0L).ok() && combined_extend.add("t", 1.0L).ok(),
           "seed extend_odds combine");
    auto same_child = [](const auto& parent, const auto&) {
        auto child = parent.as_reference();
        child.add("z", 1.0L);
        return child;
    };
    expect(combined_extend.extend_odds(same_child, odds::OddsFlags::add_combine).ok(),
           "extend_odds combine flag");
    expect(combined_extend.size() == 1 && combined_extend.find("z") != nullptr,
           "extend_odds combine merges");

    StringOdds empty_extend{identity_hash};
    expect(empty_extend.extend_odds(fan).ok() && empty_extend.size() == 0,
           "empty extend_odds is a no-op");

    StringOdds failing{identity_hash};
    expect(failing.add("u", 1.0L).ok(), "seed empty child");
    auto empty_fan = [](const StringOdds& parent, const StringEntry&) {
        return parent.as_reference();
    };
    expect(failing.extend_odds(empty_fan).error == odds::Error::zero_total,
           "extend_odds empty child");
    expect(failing.size() == 1 && failing.find("u") != nullptr, "failed extend_odds leaves state");
}

}  // namespace

int main() {
    test_remove_and_replace();
    test_add_odds_and_scale_errors();
    test_reduce_merge_extend();
    return finish_tests("long double mutate tests");
}
