#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <string>

namespace {

auto identity_hash = [](const std::string& s) { return s; };
using StringOdds = odds::OddsBigInt<std::string, std::string, decltype(identity_hash)>;
using StringEntry = StringOdds::Entry;

void test_remove_and_replace() {
    StringOdds o{identity_hash};
    expect(o.add("a", odds::BigInt{2}).ok() && o.add("b", odds::BigInt{3}).ok() &&
               o.add("c", odds::BigInt{5}).ok() && o.add("d", odds::BigInt{1}).ok() &&
               o.add("e", odds::BigInt{1}).ok() && o.add("f", odds::BigInt{1}).ok() &&
               o.add("g", odds::BigInt{1}).ok(),
           "seed remove");
    const auto missing = o.remove_hash("z");
    expect(missing.status.ok() && missing.mass.is_zero(), "missing remove_hash");
    expect(o.remove_data("a").mass == odds::BigInt{2} && !o.exists_data("a"), "remove_data");
    const auto entry =
        odds::make_entry_bigint<std::string, std::string>("b", "b", odds::BigInt{3});
    expect(o.remove_entry(entry).mass == odds::BigInt{3} && !o.exists_hash("b"), "remove_entry");

    StringOdds subset{identity_hash};
    expect(subset.add("c", odds::BigInt{1}).ok(), "subset");
    expect(o.remove_subset(subset).mass == odds::BigInt{5} && !o.exists_hash("c"),
           "remove_subset");

    StringOdds replacement{identity_hash};
    expect(replacement.add("x", odds::BigInt{1}).ok() && replacement.add("y", odds::BigInt{1}).ok(),
           "replacement");
    expect(o.replace_data_with_odds("d", replacement).ok() && !o.exists_hash("d"),
           "replace_data_with_odds");
    const auto live = *o.find("e");
    expect(o.replace_entry_with_odds(live, replacement).ok() && !o.exists_hash("e"),
           "replace_entry_with_odds");
    StringOdds odds_subset{identity_hash};
    expect(odds_subset.add("f", odds::BigInt{1}).ok(), "odds subset");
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
    expect(data_subset.add("x", odds::BigInt{1}).ok(), "data subset");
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
    expect(zero_key.add("z", odds::BigInt{0}).ok() && zero_key.add("k", odds::BigInt{1}).ok(),
           "seed zero-mass replace");
    const auto zero_status = zero_key.replace_hash_with_data("z", "q");
    expect(zero_status.error == odds::Error::zero_weight, "replace zero mass fails");
    expect(zero_key.find("z") != nullptr && zero_key.total() == odds::BigInt{1},
           "zero-mass replace leaves state");
}

void test_add_odds_and_scale() {
    StringOdds o{identity_hash};
    expect(o.add("a", odds::BigInt{4}).ok(), "seed add_odds errors");
    StringOdds extra{identity_hash};
    expect(extra.add("x", odds::BigInt{2}).ok(), "seed other");
    expect(o.add_odds(extra, odds::BigInt{}).error == odds::Error::zero_weight,
           "add_odds zero weight");
    StringOdds empty{identity_hash};
    expect(o.add_odds(empty, odds::BigInt{1}).error == odds::Error::zero_total,
           "add_odds zero total");
    expect(o.size() == 1 && o.total() == odds::BigInt{4}, "add_odds errors leave state");

    expect(o.scale(odds::BigInt{2}).ok() && o.find("a")->weight == odds::BigInt{8} &&
               o.total() == odds::BigInt{8},
           "scale multiplies");
}

void test_reduce_merge_extend() {
    StringOdds o{identity_hash};
    expect(o.add("a", odds::BigInt{4}).ok() && o.add("b", odds::BigInt{6}).ok() &&
               o.add("c", odds::BigInt{8}).ok(),
           "seed reduce_parallel");
    o.reduce_parallel(2);
    expect(o.total() == odds::BigInt{9} && o.find("a")->weight == odds::BigInt{2} &&
               o.find("b")->weight == odds::BigInt{3} && o.find("c")->weight == odds::BigInt{4},
           "reduce_parallel divides by gcd");

    StringOdds left{identity_hash};
    StringOdds right{identity_hash};
    expect(left.add("k", odds::BigInt{1}).ok() && right.add("k", odds::BigInt{2}).ok() &&
               right.add("n", odds::BigInt{3}).ok(),
           "seed merge");
    expect(left.merge(right).ok() && left.find("k")->weight == odds::BigInt{3} &&
               left.find("n")->weight == odds::BigInt{3},
           "merge sums collisions");

    auto combine = [](const std::string& a, const std::string& b) { return a + "+" + b; };
    auto combine_in_place = [](const std::string& a, const std::string&) { return a; };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine), decltype(combine_in_place)>
        combined{identity_hash, {}, combine, combine_in_place};
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine), decltype(combine_in_place)>
        operand{identity_hash, {}, combine, combine_in_place};
    expect(combined.add("k", odds::BigInt{1}).ok() && operand.add("k", odds::BigInt{2}).ok(),
           "seed merge_combine");
    expect(combined.merge_combine(operand).ok() && combined.find("k")->data == "k+k",
           "merge_combine");
    expect(combined.merge_combine_in_place(operand).ok() &&
               combined.find("k")->weight == odds::BigInt{5},
           "merge_combine_in_place");

    StringOdds missing{identity_hash};
    expect(missing.add("k", odds::BigInt{1}).ok(), "seed missing merge combine");
    StringOdds one{identity_hash};
    expect(one.add("k", odds::BigInt{1}).ok(), "operand");
    expect(missing.merge_combine(one).error == odds::Error::nil_combine_function,
           "merge_combine missing hook");
    expect(missing.find("k")->weight == odds::BigInt{1}, "failed merge leaves state");

    StringOdds labels{identity_hash};
    expect(labels.add("aa", odds::BigInt{2}).ok() && labels.add("ab", odds::BigInt{2}).ok(),
           "seed extend");
    expect(labels.extend([](const StringEntry& e) { return e.data.substr(0, 1); }).ok(), "extend");
    expect(labels.size() == 1 && labels.find("a")->weight == odds::BigInt{4}, "extend merges");
    expect(labels.extend_parallel([](const StringEntry& e) { return e.data; }, 2).ok(),
           "extend_parallel");

    auto fan = [](const StringOdds& parent, const StringEntry& entry) {
        auto child = parent.as_reference();
        child.add(entry.data + "0", odds::BigInt{1});
        child.add(entry.data + "1", odds::BigInt{1});
        return child;
    };
    StringOdds fanout{identity_hash};
    expect(fanout.add("p", odds::BigInt{2}).ok() && fanout.extend_odds(fan).ok(), "extend_odds");
    expect(fanout.exists_hash("p0") && fanout.exists_hash("p1"), "extend_odds children");
    StringOdds parallel{identity_hash};
    expect(parallel.add("q", odds::BigInt{1}).ok() && parallel.add("r", odds::BigInt{1}).ok(),
           "seed parallel fan");
    expect(parallel.extend_odds_parallel(fan, odds::OddsFlags::add_default, 2).ok(),
           "extend_odds_parallel");
    expect(parallel.exists_hash("q0") && parallel.exists_hash("r1"), "parallel children");

    auto combine_payload = [](const std::string& a, const std::string& b) { return a + b; };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine_payload)>
        combined_extend{identity_hash, {}, combine_payload};
    expect(combined_extend.add("s", odds::BigInt{1}).ok() &&
               combined_extend.add("t", odds::BigInt{1}).ok(),
           "seed extend_odds combine");
    auto same_child = [](const auto& parent, const auto&) {
        auto child = parent.as_reference();
        child.add("z", odds::BigInt{1});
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
    expect(failing.add("u", odds::BigInt{1}).ok(), "seed empty child");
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
    test_add_odds_and_scale();
    test_reduce_merge_extend();
    return finish_tests("bigint mutate tests");
}
