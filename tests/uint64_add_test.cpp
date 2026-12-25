#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace {

auto identity_hash = [](const std::string& s) { return s; };

using StringOdds = odds::OddsUint64<std::string, std::string, decltype(identity_hash)>;

std::uint64_t sum_weights(const StringOdds& o) {
    std::uint64_t sum = 0;
    for (const auto& entry : o.entries()) {
        sum += entry.weight;
    }
    return sum;
}

void test_add_fresh() {
    StringOdds o{identity_hash};
    const auto status = o.add("a", 3);
    expect(status.ok(), "fresh add succeeds");
    expect(o.total() == 3, "fresh add sets total");
    expect(o.size() == 1, "fresh add inserts one entry");
    expect(sum_weights(o) == o.total(), "fresh add keeps total invariant");
    const auto* entry = o.find("a");
    expect(entry != nullptr && entry->data == "a" && entry->weight == 3, "fresh add stores entry");
}

void test_add_collision_keeps_data() {
    StringOdds o{identity_hash};
    expect(o.add("k", 2).ok(), "first collision add");
    expect(o.add("k", 5).ok(), "second collision add");
    const auto* entry = o.find("k");
    expect(entry != nullptr && entry->weight == 7 && entry->data == "k",
           "default collision sums weight and keeps data");
    expect(o.total() == 7 && sum_weights(o) == 7, "collision total");
}

void test_add_overflow_insert() {
    StringOdds o{identity_hash};
    expect(o.add("full", std::numeric_limits<std::uint64_t>::max()).ok(), "fill total to max");
    const auto status = o.add("newkey", 1);
    expect(status.error == odds::Error::uint64_overflow, "insert overflow refused");
    expect(o.size() == 1, "insert overflow does not add entry");
}

void test_add_overflow_total_partial() {
    StringOdds o{identity_hash};
    expect(o.add("a", std::numeric_limits<std::uint64_t>::max() - 1).ok(), "near-max insert");
    const auto status = o.add("b", 2);
    expect(status.error == odds::Error::uint64_overflow, "partial total overflow refused");
    expect(o.find("b") == nullptr, "partial total overflow does not insert");
}

void test_add_overflow_entry_weight() {
    StringOdds o{identity_hash};
    expect(o.add("x", std::numeric_limits<std::uint64_t>::max()).ok(), "max weight insert");
    const auto status = o.add("x", 1);
    expect(status.error == odds::Error::uint64_overflow, "entry weight overflow refused");
    expect(o.find("x")->weight == std::numeric_limits<std::uint64_t>::max(),
           "entry weight unchanged after overflow");
}

void test_add_overflow_total_on_collision() {
    StringOdds o{identity_hash};
    expect(o.add("k", 1).ok(), "setup collision overflow");
    expect(o.add("other", std::numeric_limits<std::uint64_t>::max() - 1).ok(),
           "fill remaining total");
    const auto status = o.add("k", 1);
    expect(status.error == odds::Error::uint64_overflow, "collision total overflow refused");
    expect(o.find("k")->weight == 1, "collision overflow leaves entry weight");
}

void test_copy_on_insert() {
    int calls = 0;
    auto copy = [&calls](const std::string& s) {
        ++calls;
        return s;
    };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), decltype(copy)> o{
        identity_hash, copy};
    expect(o.add("v", 4).ok(), "copy add");
    expect(calls == 1, "insert applies copy hook once");
    expect(o.find("v")->data == "v", "insert stores cloned payload");
}

void test_add_entry_uses_cached_hash() {
    StringOdds o{identity_hash};
    const auto entry = odds::make_entry_uint64<std::string, std::string>("h", "d", 4);
    expect(o.add_entry(entry).ok(), "add entry");
    expect(o.find("h") != nullptr && o.find("h")->data == "d" && o.total() == 4, "add entry stores payload");
}

void test_add_entry_uses_copy_function() {
    int calls = 0;
    auto copy = [&calls](const std::string& s) {
        ++calls;
        return s;
    };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), decltype(copy)> o{
        identity_hash, copy};
    const auto entry = odds::make_entry_uint64<std::string, std::string>("h", "v", 4);
    expect(o.add_entry(entry).ok(), "add entry copy");
    expect(calls == 1, "add entry applies copy hook once");
    expect(o.find("h")->data == "v", "add entry stores cloned payload");
    expect(entry.data == "v", "caller entry unchanged");
}

void test_combine() {
    auto combine = [](const std::string& a, const std::string& b) { return a + ":" + b; };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine)>
        o{identity_hash, {}, combine};
    expect(o.add_combine("k", 1).ok(), "combine insert");
    expect(o.add_combine("k", 2).ok(), "combine collision");
    const auto* entry = o.find("k");
    expect(entry != nullptr && entry->data == "k:k" && entry->weight == 3, "combine merges data");
    expect(o.total() == 3, "combine total");
}

void test_combine_missing_hook() {
    StringOdds o{identity_hash};
    expect(o.add("k", 1).ok(), "setup missing combine");
    const auto status = o.add_combine("k", 1);
    expect(status.error == odds::Error::nil_combine_function, "missing combine hook refused");
    expect(o.find("k")->weight == 1, "missing combine leaves weight");
}

void test_combine_in_place() {
    int calls = 0;
    auto combine_in_place = [&calls](const std::string& a, const std::string&) {
        ++calls;
        return a;
    };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, decltype(combine_in_place)>
        o{identity_hash, {}, {}, combine_in_place};
    expect(o.add_combine_in_place("k", 1).ok(), "in-place insert");
    expect(o.add_combine_in_place("k", 2).ok(), "in-place collision");
    expect(calls == 1, "in-place combine called once");
    expect(o.find("k")->weight == 3, "in-place weight");
}

void test_combine_in_place_missing_hook() {
    StringOdds o{identity_hash};
    expect(o.add("k", 1).ok(), "setup missing in-place");
    const auto status = o.add_combine_in_place("k", 1);
    expect(status.error == odds::Error::nil_combine_in_place, "missing in-place hook refused");
}

void test_add_entry_combine() {
    auto combine = [](const std::string& a, const std::string& b) { return a + "|" + b; };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine)>
        o{identity_hash, {}, combine};
    expect(o.add_entry_combine(odds::make_entry_uint64<std::string, std::string>("h", "x", 2)).ok(),
           "entry combine insert");
    expect(o.add_entry_combine(odds::make_entry_uint64<std::string, std::string>("h", "y", 3)).ok(),
           "entry combine collision");
    const auto* entry = o.find("h");
    expect(entry != nullptr && entry->data == "x|y" && entry->weight == 5, "entry combine result");
}

void test_add_entry_combine_in_place() {
    int calls = 0;
    auto combine_in_place = [&calls](const std::string& a, const std::string&) {
        ++calls;
        return a;
    };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, decltype(combine_in_place)>
        o{identity_hash, {}, {}, combine_in_place};
    expect(o.add_entry_combine_in_place(
               odds::make_entry_uint64<std::string, std::string>("h", "p", 1))
               .ok(),
           "entry in-place insert");
    expect(o.add_entry_combine_in_place(
               odds::make_entry_uint64<std::string, std::string>("h", "q", 2))
               .ok(),
           "entry in-place collision");
    expect(calls == 1 && o.find("h")->weight == 3, "entry in-place result");
}

void test_combine_collision_total_overflow() {
    auto combine = [](const std::string& a, const std::string& b) { return a + b; };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine)>
        o{identity_hash, {}, combine};
    expect(o.add_combine("k", 1).ok(), "setup combine total overflow");
    expect(o.add("other", std::numeric_limits<std::uint64_t>::max() - 1).ok(),
           "fill remaining total");
    const auto status = o.add_combine("k", 1);
    expect(status.error == odds::Error::uint64_overflow, "combine total overflow refused");
    expect(o.find("k")->weight == 1, "combine total overflow leaves weight");
}

void test_combine_in_place_collision_total_overflow() {
    auto combine_in_place = [](const std::string& a, const std::string&) { return a; };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, decltype(combine_in_place)>
        o{identity_hash, {}, {}, combine_in_place};
    expect(o.add_combine_in_place("k", 1).ok(), "setup in-place total overflow");
    expect(o.add("other", std::numeric_limits<std::uint64_t>::max() - 1).ok(),
           "fill remaining total");
    const auto status = o.add_combine_in_place("k", 1);
    expect(status.error == odds::Error::uint64_overflow, "in-place total overflow refused");
}

void test_combine_collision_entry_overflow() {
    auto combine = [](const std::string& a, const std::string& b) { return a + b; };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine)>
        o{identity_hash, {}, combine};
    expect(o.add_combine("k", std::numeric_limits<std::uint64_t>::max()).ok(),
           "setup combine entry overflow");
    const auto status = o.add_combine("k", 1);
    expect(status.error == odds::Error::uint64_overflow, "combine entry overflow refused");
}

void test_combine_in_place_collision_entry_overflow() {
    auto combine_in_place = [](const std::string& a, const std::string&) { return a; };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, decltype(combine_in_place)>
        o{identity_hash, {}, {}, combine_in_place};
    expect(o.add_combine_in_place("k", std::numeric_limits<std::uint64_t>::max()).ok(),
           "setup in-place entry overflow");
    const auto status = o.add_combine_in_place("k", 1);
    expect(status.error == odds::Error::uint64_overflow, "in-place entry overflow refused");
}

void test_combine_in_place_updates_value_data() {
    struct Payload {
        int n;
    };
    auto hash = [](const Payload& p) { return p.n; };
    auto combine_in_place = [](const Payload& a, const Payload& b) {
        return Payload{a.n + b.n};
    };
    odds::OddsUint64<Payload, int, decltype(hash), odds::IdentityCopy, odds::NoHook,
                     decltype(combine_in_place)>
        o{hash, {}, {}, combine_in_place};
    expect(o.add_combine_in_place(Payload{1}, 1).ok(), "value in-place insert");
    expect(o.add_combine_in_place(Payload{1}, 2).ok(), "value in-place collision");
    expect(o.find(1)->data.n == 2, "in-place combine updates stored value");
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
    using PtrOdds = odds::OddsUint64<Payload, std::string, decltype(collide_hash), decltype(copy),
                                     decltype(combine), decltype(combine_in_place)>;

    PtrOdds combined{collide_hash, copy, combine, combine_in_place};
    auto stored = std::make_shared<std::string>("K");
    expect(combined.add_combine(stored, 1).ok(), "seed mutating combine");
    const auto kept = combined.find("k")->data;
    auto incoming = std::make_shared<std::string>("K");
    expect(combined.add_combine(incoming, 1).ok(), "mutating add_combine");
    expect(*incoming == "K", "add_combine hook write leaves caller payload");
    expect(*stored == "K" && *kept == "K", "add_combine hook write leaves stored payload");
    expect(combined.find("k") != nullptr && *combined.find("k")->data == "combined",
           "add_combine stores hook result");

    PtrOdds inplace{collide_hash, copy, combine, combine_in_place};
    auto inplace_stored = std::make_shared<std::string>("K");
    expect(inplace.add_combine_in_place(inplace_stored, 1).ok(), "seed mutating in-place");
    const auto inplace_kept = inplace.find("k")->data;
    auto inplace_incoming = std::make_shared<std::string>("K");
    expect(inplace.add_combine_in_place(inplace_incoming, 1).ok(), "mutating add_combine_in_place");
    expect(*inplace_incoming == "K", "add_combine_in_place hook write leaves caller payload");
    expect(*inplace_stored == "K" && *inplace_kept == "K",
           "add_combine_in_place hook write leaves stored payload");
    expect(inplace.find("k") != nullptr && *inplace.find("k")->data == "combined",
           "add_combine_in_place stores hook result");

    PtrOdds left{collide_hash, copy, combine, combine_in_place};
    PtrOdds right{collide_hash, copy, combine, combine_in_place};
    expect(left.add_combine(std::make_shared<std::string>("K"), 1).ok() &&
               right.add_combine(std::make_shared<std::string>("K"), 1).ok(),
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
    expect(merge_inplace.add_combine_in_place(std::make_shared<std::string>("K"), 1).ok() &&
               merge_operand.add_combine_in_place(std::make_shared<std::string>("K"), 1).ok(),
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
    using ParentOdds = odds::OddsUint64<Payload, std::string, decltype(parent_hash), decltype(copy),
                                        decltype(combine), decltype(combine_in_place)>;
    std::vector<Payload> child_payloads;
    auto fan = [&child_payloads](const ParentOdds& parent, const ParentOdds::Entry&) {
        auto child = parent.as_reference();
        auto payload = std::make_shared<std::string>("K");
        child_payloads.push_back(payload);
        child.add(payload, 1);
        return child;
    };
    ParentOdds extended{parent_hash, copy, combine, combine_in_place};
    expect(extended.add(std::make_shared<std::string>("p0"), 1).ok() &&
               extended.add(std::make_shared<std::string>("p1"), 1).ok(),
           "seed extend_odds combine clone");
    expect(extended.extend_odds(fan, odds::OddsFlags::add_combine).ok(),
           "mutating extend_odds combine");
    expect(child_payloads.size() == 2 && *child_payloads[0] == "K" && *child_payloads[1] == "K",
           "extend_odds combine hook write leaves child payloads");
    expect(extended.find("K") != nullptr && *extended.find("K")->data == "combined",
           "extend_odds combine stores hook result");

    child_payloads.clear();
    ParentOdds extended_inplace{parent_hash, copy, combine, combine_in_place};
    expect(extended_inplace.add(std::make_shared<std::string>("p0"), 1).ok() &&
               extended_inplace.add(std::make_shared<std::string>("p1"), 1).ok(),
           "seed extend_odds in-place clone");
    expect(extended_inplace.extend_odds(fan, odds::OddsFlags::add_combine_in_place).ok(),
           "mutating extend_odds combine_in_place");
    expect(child_payloads.size() == 2 && *child_payloads[0] == "K" && *child_payloads[1] == "K",
           "extend_odds in-place hook write leaves child payloads");
    expect(extended_inplace.find("K") != nullptr && *extended_inplace.find("K")->data == "combined",
           "extend_odds in-place stores hook result");
}

void test_index_grows() {
    StringOdds o{identity_hash};
    for (int i = 0; i < 32; ++i) {
        expect(o.add("k" + std::to_string(i), 1).ok(), "growth insert");
    }
    expect(o.size() == 32 && o.total() == 32, "index growth keeps all entries");
    expect(o.find("k31") != nullptr, "lookup after growth");
}

}  // namespace

int main() {
    test_add_fresh();
    test_add_collision_keeps_data();
    test_add_overflow_insert();
    test_add_overflow_total_partial();
    test_add_overflow_entry_weight();
    test_add_overflow_total_on_collision();
    test_copy_on_insert();
    test_add_entry_uses_cached_hash();
    test_add_entry_uses_copy_function();
    test_combine();
    test_combine_missing_hook();
    test_combine_in_place();
    test_combine_in_place_missing_hook();
    test_add_entry_combine();
    test_add_entry_combine_in_place();
    test_combine_collision_total_overflow();
    test_combine_in_place_collision_total_overflow();
    test_combine_collision_entry_overflow();
    test_combine_in_place_collision_entry_overflow();
    test_combine_in_place_updates_value_data();
    test_combine_clones_pointer_payload();
    test_index_grows();
    return finish_tests("uint64 add tests");
}
