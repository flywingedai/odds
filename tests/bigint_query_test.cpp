#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cmath>
#include <limits>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <utility>

namespace {

auto identity_hash = [](const std::string& s) { return s; };
using StringOdds = odds::OddsBigInt<std::string, std::string, decltype(identity_hash)>;
using StringEntry = StringOdds::Entry;

void test_construct_copy_clear_move() {
    StringOdds o{identity_hash};
    expect(o.size() == 0 && o.total().is_zero(), "constructor starts empty");
    expect(o.hash_function("a") == "a" && o.copy_function(std::string{"b"}) == "b",
           "default hooks");
    expect(o.add("a", odds::BigInt{2}).ok(), "seed copy");
    const auto snapshot = o.copy();
    expect(snapshot.find("a") != nullptr && snapshot.total() == odds::BigInt{2},
           "copy clones entries");
    const auto ref = o.as_reference();
    expect(ref.size() == 0 && ref.hash_function("z") == "z", "as_reference is empty");
    o.clear();
    expect(o.size() == 0 && o.total().is_zero(), "clear drops entries");
    expect(snapshot.find("a") != nullptr, "copy is independent");

    StringOdds moved_src{identity_hash};
    expect(moved_src.add("c", odds::BigInt{4}).ok(), "seed move");
    StringOdds moved{std::move(moved_src)};
    expect(moved.find("c") != nullptr && moved.total() == odds::BigInt{4}, "move construct");
    StringOdds assigned{identity_hash};
    assigned = std::move(moved);
    expect(assigned.find("c")->weight == odds::BigInt{4}, "move assign");
}

void test_empty_sample_and_query() {
    StringOdds empty{identity_hash};
    expect(!empty.sample().has_value(), "empty sample()");
    std::mt19937_64 rng{1};
    expect(!empty.sample(rng).has_value(), "empty sample(rng)");
    expect(!empty.min_entry().has_value() && !empty.max_entry().has_value(), "empty min/max");
    expect(empty.weight_as_percent(odds::BigInt{1}) == 0.0, "percent of empty is 0");
    expect(empty.to_string() == "OddsBigInt{total:0 entries:[]}", "empty to_string");
    expect(empty.hash_weights().empty(), "empty hash_weights");
    expect(!empty.exists_hash("a") && !empty.first().has_value(), "empty exists and first");
    expect(empty.condition_all_true([](const StringEntry&) { return false; }), "empty all_true");
    expect(empty.condition_all_false([](const StringEntry&) { return true; }), "empty all_false");
}

void test_introspection() {
    StringOdds o{identity_hash};
    expect(o.add("lo", odds::BigInt{1}).ok() && o.add("hi", odds::BigInt{3}).ok(), "seed query");
    expect(o.exists_hash("lo") && o.exists_data("hi") && o.first() == "lo", "exists and first");
    const auto lo = o.min_entry();
    const auto hi = o.max_entry();
    expect(lo.has_value() && lo->data == "lo" && hi.has_value() && hi->data == "hi", "min/max");
    expect(std::abs(o.weight_as_percent(odds::BigInt{1}) - 25.0) < 1e-12, "weight_as_percent");
    const auto text = o.to_string();
    expect(text.find("OddsBigInt{total:4 entries:[") == 0, "to_string prefix");

    const auto ordered = o.sorted_entries([](const StringEntry& a, const StringEntry& b) {
        return odds::sort_weight_asc_bigint(a, b) < 0;
    });
    expect(ordered.size() == 2 && ordered.front()->weight == odds::BigInt{1}, "sorted_entries");

    std::set<std::string> keys;
    odds::BigInt sum;
    for (const auto& [hash, weight] : o.hash_weights()) {
        keys.insert(hash);
        sum += weight;
    }
    expect(keys.count("lo") == 1 && keys.count("hi") == 1 && sum == odds::BigInt{4},
           "hash_weights");

    std::mt19937_64 rng{1};
    const auto drawn = o.sample(rng);
    expect(drawn.has_value() && (drawn->data == "lo" || drawn->data == "hi"), "seeded sample");
}

void test_first_without_default_ctor() {
    struct Payload {
        int value;
        explicit Payload(int v) : value(v) {}
    };
    auto hash = [](const Payload& p) { return p.value; };
    using PayloadOdds = odds::OddsBigInt<Payload, int, decltype(hash)>;
    PayloadOdds o{hash};
    expect(!o.first().has_value(), "empty first without default ctor");
    expect(o.add(Payload{7}, odds::BigInt{1}).ok(), "seed first without default ctor");
    const auto got = o.first();
    expect(got.has_value() && got->value == 7, "first without default ctor");
}

void test_conditions_split_translate() {
    StringOdds o{identity_hash};
    expect(o.add("a", odds::BigInt{1}).ok() && o.add("b", odds::BigInt{2}).ok() &&
               o.add("c", odds::BigInt{3}).ok(),
           "seed split");
    expect(o.condition_weight([](const StringEntry& e) { return e.data != "c"; }) ==
               odds::BigInt{3},
           "condition_weight");
    expect(o.condition_all_true([](const StringEntry& e) { return !e.weight.is_zero(); }),
           "all_true");
    expect(!o.condition_all_false([](const StringEntry& e) { return e.data == "a"; }), "all_false");
    const auto parts = o.split_by_conditions([](const StringEntry& e) { return e.data == "a"; },
                                             [](const StringEntry& e) { return e.data == "b"; });
    expect(parts.size() == 3 && parts[0].find("a") && parts[1].find("b") && parts[2].find("c"),
           "split_by_conditions");

    o.remove_condition([](const StringEntry& e) { return e.data == "c"; });
    expect(o.size() == 2 && !o.exists_hash("c"), "remove_condition");

    StringOdds stale{identity_hash};
    expect(stale.add_entry(odds::make_entry_bigint<std::string, std::string>("old", "new",
                                                                            odds::BigInt{4}))
               .ok(),
           "insert stale hash");
    expect(stale.update_hashes().ok() && stale.exists_hash("new") && !stale.exists_hash("old"),
           "update_hashes rekeys");

    auto mapped = o.translate<int, int>([](const StringEntry& e) {
        return static_cast<int>(e.data.front());
    }, [](int n) { return n; });
    expect(mapped.size() == 2 && mapped.find(static_cast<int>('a')) != nullptr &&
               mapped.find(static_cast<int>('b')) != nullptr,
           "translate maps payloads");
}

void test_weight_as_percent_huge_masses() {
    odds::BigInt mass;
    odds::set_bit(mass, 2600);
    const odds::BigInt total = mass + mass + mass + mass;

    StringOdds labels{identity_hash};
    expect(labels.add("hit", mass).ok(), "seed huge percent");
    expect(labels.add("miss", total - mass).ok(), "seed huge complement");

    const double percent = labels.weight_as_percent(mass);
    expect(std::isfinite(percent), "huge weight_as_percent is finite");
    expect(std::abs(percent - 25.0) < 1e-9, "huge weight_as_percent is 25%");

    StringOdds equal{identity_hash};
    expect(equal.add("only", mass).ok(), "seed equal huge mass");
    const double hundred = equal.weight_as_percent(mass);
    expect(std::isfinite(hundred) && std::abs(hundred - 100.0) < 1e-9,
           "equal huge masses yield 100%");

    StringOdds empty{identity_hash};
    expect(empty.weight_as_percent(mass) == 0.0, "empty total still yields 0%");

    odds::BigInt weight_2_1020;
    odds::set_bit(weight_2_1020, 1020);
    StringOdds pm{identity_hash};
    expect(pm.add("a", weight_2_1020).ok() && pm.add("b", weight_2_1020).ok() &&
               pm.add("c", weight_2_1020).ok() && pm.add("d", weight_2_1020).ok(),
           "seed 2^1020 quarter mass");
    expect(std::abs(pm.weight_as_percent(weight_2_1020) - 25.0) < 1e-9,
           "pre-multiply 100*2^1020 over 4*2^1020 is 25%");

    StringOdds over{identity_hash};
    expect(over.add("big", total).ok(), "seed above-total weight");
    expect(over.weight_as_percent(total + mass) > 100.0, "weight above total exceeds 100%");

    odds::BigInt tiny_total;
    odds::set_bit(tiny_total, 1076);
    StringOdds subn{identity_hash};
    expect(subn.add("hit", odds::BigInt{1}).ok() &&
               subn.add("miss", tiny_total - odds::BigInt{1}).ok(),
           "seed subnormal percent");
    const double subnormal_percent = subn.weight_as_percent(odds::BigInt{1});
    const double subnormal_expected = 25.0 * std::numeric_limits<double>::denorm_min();
    expect(subnormal_percent == subnormal_expected,
           "subnormal percentage from exact 100/total");
}

void test_translate_clones_pointer_payload() {
    using Payload = std::shared_ptr<std::string>;
    using PtrEntry = odds::EntryBigInt<Payload, std::string>;
    auto hash = [](const Payload& p) { return *p; };
    auto copy = [](const Payload& p) { return std::make_shared<std::string>(*p); };
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy)> o{hash, copy};
    expect(o.add(std::make_shared<std::string>("keep"), odds::BigInt{1}).ok(),
           "seed translate clone");
    const auto kept = o.find("keep")->data;
    auto mapped = o.translate<int, int>([](const PtrEntry& entry) {
        *entry.data = "mutated-translate";
        return 1;
    }, [](int n) { return n; });
    expect(mapped.size() == 1 && mapped.find(1) != nullptr, "translate with mutating map");
    expect(*kept == "keep", "translate mapper write leaves source payload");
    expect(o.find("keep") != nullptr && *o.find("keep")->data == "keep",
           "translate leaves source distribution unchanged");
}

}  // namespace

int main() {
    test_construct_copy_clear_move();
    test_empty_sample_and_query();
    test_introspection();
    test_first_without_default_ctor();
    test_conditions_split_translate();
    test_weight_as_percent_huge_masses();
    test_translate_clones_pointer_payload();
    return finish_tests("bigint query tests");
}
