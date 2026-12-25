#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <utility>

namespace {

auto identity_hash = [](const std::string& s) { return s; };
using StringOdds = odds::OddsUint64<std::string, std::string, decltype(identity_hash)>;
using StringEntry = StringOdds::Entry;

void test_clear_and_move() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2).ok() && o.add("b", 3).ok(), "seed clear");
    o.clear();
    expect(o.size() == 0 && o.total() == 0 && o.entries().empty(), "clear drops entries");
    expect(o.hash_function("z") == "z", "clear keeps hash hook");

    expect(o.add("c", 4).ok(), "reuse after clear");
    StringOdds moved{std::move(o)};
    expect(moved.size() == 1 && moved.find("c") != nullptr && moved.total() == 4, "move construct");
    StringOdds assigned{identity_hash};
    assigned = std::move(moved);
    expect(assigned.size() == 1 && assigned.find("c")->weight == 4, "move assign");
}

void test_empty_sample_and_query() {
    StringOdds empty{identity_hash};
    expect(!empty.sample().has_value(), "empty sample()");
    std::mt19937_64 rng{1};
    expect(!empty.sample(rng).has_value(), "empty sample(rng)");
    expect(!empty.min_entry().has_value() && !empty.max_entry().has_value(),
           "empty min/max");
    expect(empty.weight_as_percent(5) == 0.0, "percent of empty is 0");
    expect(empty.to_string() == "OddsUint64{total:0 entries:[]}", "empty to_string");
    expect(empty.hash_weights().empty(), "empty hash_weights");
    expect(empty.condition_all_true([](const StringEntry&) { return false; }),
           "empty all_true");
    expect(empty.condition_all_false([](const StringEntry&) { return true; }),
           "empty all_false");
}

void test_min_max_percent_string_weights() {
    StringOdds o{identity_hash};
    expect(o.add("lo", 1).ok() && o.add("hi", 3).ok(), "seed query");
    const auto lo = o.min_entry();
    const auto hi = o.max_entry();
    expect(lo.has_value() && lo->data == "lo" && lo->weight == 1, "min_entry");
    expect(hi.has_value() && hi->data == "hi" && hi->weight == 3, "max_entry");
    expect(std::abs(o.weight_as_percent(1) - 25.0) < 1e-12, "weight_as_percent");

    const auto text = o.to_string();
    expect(text.find("OddsUint64{total:4 entries:[") == 0, "to_string prefix");
    expect(text.find("lo:1") != std::string::npos && text.find("hi:3") != std::string::npos,
           "to_string lists payloads");

    const auto pairs = o.hash_weights();
    expect(pairs.size() == 2, "hash_weights size");
    std::uint64_t sum = 0;
    std::set<std::string> keys;
    for (const auto& [hash, weight] : pairs) {
        keys.insert(hash);
        sum += weight;
    }
    expect(keys.count("lo") == 1 && keys.count("hi") == 1 && sum == 4, "hash_weights contents");
}

void test_conditions_and_split() {
    StringOdds o{identity_hash};
    expect(o.add("a", 1).ok() && o.add("b", 2).ok() && o.add("c", 3).ok(), "seed split");
    expect(o.condition_all_true([](const StringEntry& e) { return e.weight > 0; }),
           "all_true holds");
    expect(!o.condition_all_true([](const StringEntry& e) { return e.data == "a"; }),
           "all_true fails");
    expect(o.condition_all_false([](const StringEntry& e) { return e.data == "z"; }),
           "all_false holds");
    expect(!o.condition_all_false([](const StringEntry& e) { return e.data == "a"; }),
           "all_false fails");

    const auto parts = o.split_by_conditions(
        [](const StringEntry& e) { return e.data == "a"; },
        [](const StringEntry& e) { return e.data == "b"; });
    expect(parts.size() == 3, "split yields preds plus remainder");
    expect(parts[0].size() == 1 && parts[0].find("a") != nullptr, "split first predicate");
    expect(parts[1].size() == 1 && parts[1].find("b") != nullptr, "split second predicate");
    expect(parts[2].size() == 1 && parts[2].find("c") != nullptr, "split remainder");
    expect(o.size() == 3, "split leaves source unchanged");
}

void test_translate() {
    StringOdds o{identity_hash};
    expect(o.add("aa", 2).ok() && o.add("bbb", 3).ok(), "seed translate");
    auto mapped = o.translate<int, int>([](const StringEntry& e) {
        return static_cast<int>(e.data.size());
    }, [](int n) { return n; });
    expect(mapped.size() == 2 && mapped.find(2) != nullptr && mapped.find(2)->weight == 2,
           "translate maps payload and weight");
    expect(mapped.find(3) != nullptr && mapped.find(3)->weight == 3, "translate second key");

    auto collided = o.translate<std::string, std::string>(
        [](const StringEntry&) { return std::string{"x"}; }, identity_hash);
    expect(collided.size() == 1 && collided.find("x") != nullptr && collided.find("x")->weight == 5 &&
               collided.total() == 5,
           "translate merges colliding mapped keys");
}

void test_translate_clones_pointer_payload() {
    using Payload = std::shared_ptr<std::string>;
    using PtrEntry = odds::EntryUint64<Payload, std::string>;
    auto hash = [](const Payload& p) { return *p; };
    auto copy = [](const Payload& p) { return std::make_shared<std::string>(*p); };
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy)> o{hash, copy};
    expect(o.add(std::make_shared<std::string>("keep"), 1).ok(), "seed translate clone");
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
    test_clear_and_move();
    test_empty_sample_and_query();
    test_min_max_percent_string_weights();
    test_conditions_and_split();
    test_translate();
    test_translate_clones_pointer_payload();
    return finish_tests("uint64 query tests");
}
