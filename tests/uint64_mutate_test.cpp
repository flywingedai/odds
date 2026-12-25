#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

namespace {

auto identity_hash = [](const std::string& s) { return s; };
using StringOdds = odds::OddsUint64<std::string, std::string, decltype(identity_hash)>;
using StringEntry = StringOdds::Entry;

std::uint64_t sum_weights(const StringOdds& o) {
    std::uint64_t sum = 0;
    for (const auto& entry : o.entries()) {
        sum += entry.weight;
    }
    return sum;
}

void test_remove_variants() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2).ok() && o.add("b", 3).ok() && o.add("c", 5).ok(), "seed remove");
    const auto missing = o.remove_hash("z");
    expect(missing.status.ok() && missing.mass == 0 && o.size() == 3, "missing remove_hash");

    const auto by_data = o.remove_data("a");
    expect(by_data.status.ok() && by_data.mass == 2 && !o.exists_data("a"), "remove_data");
    const auto entry = odds::make_entry_uint64<std::string, std::string>("b", "b", 3);
    const auto by_entry = o.remove_entry(entry);
    expect(by_entry.status.ok() && by_entry.mass == 3 && !o.exists_hash("b"), "remove_entry");
    expect(o.size() == 1 && o.total() == 5, "remove variants leave remaining mass");
}

void test_replace_all_and_errors() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2).ok() && o.add("b", 2).ok() && o.add("c", 2).ok() && o.add("d", 2).ok() &&
               o.add("e", 2).ok() && o.add("f", 2).ok() && o.add("g", 2).ok(),
           "seed replace");

    StringOdds replacement{identity_hash};
    expect(replacement.add("x", 1).ok() && replacement.add("y", 1).ok(), "seed replacement");

    expect(o.replace_data_with_odds("a", replacement).ok(), "replace_data_with_odds");
    expect(!o.exists_hash("a") && o.exists_hash("x"), "replace_data_with_odds swaps");

    const auto live = *o.find("b");
    expect(o.replace_entry_with_odds(live, replacement).ok(), "replace_entry_with_odds");
    expect(!o.exists_hash("b"), "replace_entry_with_odds removes key");

    StringOdds subset{identity_hash};
    expect(subset.add("c", 1).ok(), "subset for odds");
    expect(o.replace_subset_with_odds(subset, replacement).ok(), "replace_subset_with_odds");
    expect(!o.exists_hash("c"), "replace_subset_with_odds removes subset");

    expect(o.replace_hash_with_data("d", "dd").ok(), "replace_hash_with_data");
    expect(!o.exists_hash("d") && o.find("dd") != nullptr, "replace_hash_with_data stores");

    const auto e_entry = *o.find("e");
    expect(o.replace_entry_with_data(e_entry, "ee").ok(), "replace_entry_with_data");
    expect(!o.exists_hash("e") && o.find("ee") != nullptr, "replace_entry_with_data stores");

    StringOdds data_subset{identity_hash};
    expect(data_subset.add("f", 1).ok(), "subset for data");
    expect(o.replace_subset_with_data(data_subset, "ff").ok(), "replace_subset_with_data");
    expect(!o.exists_hash("f") && o.find("ff") != nullptr, "replace_subset_with_data stores");

    const auto before = o.copy();
    const auto missing = o.replace_hash_with_odds("missing", replacement);
    expect(missing.error == odds::Error::zero_weight, "replace missing key fails");
    expect(o.size() == before.size() && o.total() == before.total(),
           "failed replace leaves state");

    StringOdds zero_key{identity_hash};
    expect(zero_key.add("z", 0).ok() && zero_key.add("k", 1).ok(), "seed zero-mass replace");
    const auto zero_status = zero_key.replace_hash_with_data("z", "q");
    expect(zero_status.error == odds::Error::zero_weight, "replace zero mass fails");
    expect(zero_key.find("z") != nullptr && zero_key.total() == 1, "zero-mass replace leaves state");
}

void test_add_odds_errors() {
    StringOdds o{identity_hash};
    expect(o.add("a", 4).ok(), "seed add_odds errors");
    StringOdds extra{identity_hash};
    expect(extra.add("x", 2).ok(), "seed other");
    const auto zero_weight = o.add_odds(extra, 0);
    expect(zero_weight.error == odds::Error::zero_weight, "add_odds zero weight");
    expect(o.size() == 1 && o.total() == 4, "zero weight leaves state");

    StringOdds empty{identity_hash};
    const auto zero_total = o.add_odds(empty, 1);
    expect(zero_total.error == odds::Error::zero_total, "add_odds zero total");
    expect(o.size() == 1 && o.total() == 4, "zero total leaves state");

    StringOdds huge{identity_hash};
    expect(huge.add("h", std::numeric_limits<std::uint64_t>::max()).ok(), "seed overflow receiver");
    StringOdds other{identity_hash};
    expect(other.add("y", 2).ok(), "seed overflow other");
    const auto overflow = huge.add_odds(other, 1);
    expect(overflow.error == odds::Error::uint64_overflow, "add_odds overflow refused");
    expect(huge.size() == 1 && huge.total() == std::numeric_limits<std::uint64_t>::max(),
           "add_odds overflow leaves state");
}

void test_scale_overflow_and_reduce_parallel() {
    StringOdds o{identity_hash};
    expect(o.add("a", std::numeric_limits<std::uint64_t>::max() / 2 + 1).ok(), "seed scale overflow");
    const auto status = o.scale(2);
    expect(status.error == odds::Error::uint64_overflow, "scale overflow refused");
    expect(o.find("a")->weight == std::numeric_limits<std::uint64_t>::max() / 2 + 1,
           "scale overflow leaves weight");

    StringOdds reduced{identity_hash};
    expect(reduced.add("a", 4).ok() && reduced.add("b", 6).ok() && reduced.add("c", 8).ok(),
           "seed reduce_parallel");
    reduced.reduce_parallel(2);
    expect(reduced.total() == 9 && reduced.find("a")->weight == 2 && reduced.find("b")->weight == 3 &&
               reduced.find("c")->weight == 4,
           "reduce_parallel divides by gcd");
    expect(sum_weights(reduced) == reduced.total(), "reduce_parallel invariant");
}

void test_merge_combine_paths() {
    auto combine = [](const std::string& a, const std::string& b) { return a + "+" + b; };
    auto combine_in_place = [](const std::string& a, const std::string&) { return a; };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine), decltype(combine_in_place)>
        left{identity_hash, {}, combine, combine_in_place};
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine), decltype(combine_in_place)>
        right{identity_hash, {}, combine, combine_in_place};
    expect(left.add("k", 1).ok() && right.add("k", 2).ok() && right.add("n", 3).ok(),
           "seed merge_combine");
    expect(left.merge_combine(right).ok(), "merge_combine succeeds");
    expect(left.find("k")->data == "k+k" && left.find("k")->weight == 3 && left.find("n")->weight == 3,
           "merge_combine merges payload");

    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine), decltype(combine_in_place)>
        inplace{identity_hash, {}, combine, combine_in_place};
    expect(inplace.add("k", 1).ok(), "seed merge_combine_in_place");
    expect(inplace.merge_combine_in_place(right).ok(), "merge_combine_in_place succeeds");
    expect(inplace.find("k")->weight == 3 && inplace.find("n")->weight == 3,
           "merge_combine_in_place sums");

    StringOdds missing{identity_hash};
    expect(missing.add("k", 1).ok(), "seed missing merge combine");
    StringOdds operand{identity_hash};
    expect(operand.add("k", 1).ok(), "seed missing merge operand");
    const auto status = missing.merge_combine(operand);
    expect(status.error == odds::Error::nil_combine_function, "merge_combine missing hook");
    expect(missing.find("k")->weight == 1, "failed merge_combine leaves state");

    StringOdds overflow{identity_hash};
    expect(overflow.add("k", std::numeric_limits<std::uint64_t>::max()).ok(), "seed merge overflow");
    StringOdds one{identity_hash};
    expect(one.add("k", 1).ok(), "seed merge overflow operand");
    const auto overflow_status = overflow.merge(one);
    expect(overflow_status.error == odds::Error::uint64_overflow, "merge overflow refused");
    expect(overflow.find("k")->weight == std::numeric_limits<std::uint64_t>::max(),
           "merge overflow leaves state");
}

void test_extend_paths() {
    StringOdds o{identity_hash};
    expect(o.add("aa", 2).ok() && o.add("ab", 2).ok(), "seed extend_parallel");
    expect(o.extend_parallel([](const StringEntry& e) { return e.data.substr(0, 1); }, 2).ok(),
           "extend_parallel maps");
    expect(o.size() == 1 && o.find("a") != nullptr && o.find("a")->weight == 4,
           "extend_parallel merges collisions");

    auto fan = [](const StringOdds& parent, const StringEntry& entry) {
        auto child = parent.as_reference();
        child.add(entry.data + "0", 1);
        child.add(entry.data + "1", 1);
        return child;
    };
    StringOdds fanout{identity_hash};
    expect(fanout.add("p", 2).ok(), "seed extend_odds");
    expect(fanout.extend_odds(fan).ok(), "extend_odds succeeds");
    expect(fanout.exists_hash("p0") && fanout.exists_hash("p1"), "extend_odds children");

    StringOdds parallel{identity_hash};
    expect(parallel.add("q", 1).ok() && parallel.add("r", 1).ok(), "seed extend_odds_parallel");
    expect(parallel.extend_odds_parallel(fan, odds::OddsFlags::add_default, 2).ok(),
           "extend_odds_parallel succeeds");
    expect(parallel.exists_hash("q0") && parallel.exists_hash("r1"), "extend_odds_parallel children");

    auto combine = [](const std::string& a, const std::string& b) { return a + b; };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine)>
        combined{identity_hash, {}, combine};
    expect(combined.add("s", 1).ok() && combined.add("t", 1).ok(), "seed extend_odds combine");
    auto same_child = [](const auto& parent, const auto&) {
        auto child = parent.as_reference();
        child.add("z", 1);
        return child;
    };
    expect(combined.extend_odds(same_child, odds::OddsFlags::add_combine).ok(),
           "extend_odds combine flag");
    expect(combined.size() == 1 && combined.find("z") != nullptr, "extend_odds combine merges");

    StringOdds empty{identity_hash};
    expect(empty.extend_odds(fan).ok() && empty.size() == 0, "empty extend_odds is a no-op");

    StringOdds failing{identity_hash};
    expect(failing.add("u", 1).ok(), "seed extend_odds zero child");
    auto empty_fan = [](const StringOdds& parent, const StringEntry&) {
        return parent.as_reference();
    };
    const auto status = failing.extend_odds(empty_fan);
    expect(status.error == odds::Error::zero_total, "extend_odds empty child fails");
    expect(failing.size() == 1 && failing.find("u") != nullptr, "failed extend_odds leaves state");
}

}  // namespace

int main() {
    test_remove_variants();
    test_replace_all_and_errors();
    test_add_odds_errors();
    test_scale_overflow_and_reduce_parallel();
    test_merge_combine_paths();
    test_extend_paths();
    return finish_tests("uint64 mutate tests");
}
