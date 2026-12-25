#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <memory>
#include <string>
#include <vector>

namespace {

auto identity_hash = [](const std::string& s) { return s; };
using StringOdds = odds::OddsBigInt<std::string, std::string, decltype(identity_hash)>;

void test_add_entry_and_copy() {
    StringOdds o{identity_hash};
    const auto entry =
        odds::make_entry_bigint<std::string, std::string>("h", "d", odds::BigInt{4});
    expect(o.add_entry(entry).ok(), "add entry");
    expect(o.find("h") != nullptr && o.find("h")->data == "d" && o.total() == odds::BigInt{4},
           "add entry stores payload");

    int calls = 0;
    auto copy = [&calls](const std::string& s) {
        ++calls;
        return s;
    };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), decltype(copy)> copied{
        identity_hash, copy};
    expect(copied.add("v", odds::BigInt{1}).ok() && calls == 1, "insert applies copy hook");
    expect(copied.add_entry(odds::make_entry_bigint<std::string, std::string>("h", "v",
                                                                              odds::BigInt{2}))
                   .ok() &&
               calls == 2,
           "add_entry applies copy hook");
}

void test_combine_paths() {
    auto combine = [](const std::string& a, const std::string& b) { return a + ":" + b; };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine)>
        o{identity_hash, {}, combine};
    expect(o.add_combine("k", odds::BigInt{1}).ok() && o.add_combine("k", odds::BigInt{2}).ok(),
           "combine add");
    expect(o.find("k")->data == "k:k" && o.find("k")->weight == odds::BigInt{3},
           "combine merges data");
    expect(o.add_entry_combine(
               odds::make_entry_bigint<std::string, std::string>("k", "z", odds::BigInt{1}))
               .ok(),
           "entry combine");
    expect(o.find("k")->data == "k:k:z", "entry combine merges");

    StringOdds missing{identity_hash};
    expect(missing.add("k", odds::BigInt{1}).ok(), "setup missing combine");
    const auto status = missing.add_combine("k", odds::BigInt{1});
    expect(status.error == odds::Error::nil_combine_function, "missing combine hook");
    expect(missing.find("k")->weight == odds::BigInt{1}, "missing combine leaves weight");
}

void test_combine_in_place_paths() {
    int calls = 0;
    auto combine_in_place = [&calls](const std::string& a, const std::string&) {
        ++calls;
        return a;
    };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, decltype(combine_in_place)>
        o{identity_hash, {}, {}, combine_in_place};
    expect(o.add_combine_in_place("k", odds::BigInt{1}).ok() &&
               o.add_combine_in_place("k", odds::BigInt{2}).ok(),
           "in-place add");
    expect(calls == 1 && o.find("k")->weight == odds::BigInt{3}, "in-place combine called");
    expect(o.add_entry_combine_in_place(
               odds::make_entry_bigint<std::string, std::string>("k", "q", odds::BigInt{1}))
               .ok(),
           "entry in-place");
    expect(calls == 2 && o.find("k")->weight == odds::BigInt{4}, "entry in-place result");

    StringOdds missing{identity_hash};
    expect(missing.add("k", odds::BigInt{1}).ok(), "setup missing in-place");
    const auto status = missing.add_combine_in_place("k", odds::BigInt{1});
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
    using PtrOdds = odds::OddsBigInt<Payload, std::string, decltype(collide_hash), decltype(copy),
                                     decltype(combine), decltype(combine_in_place)>;

    PtrOdds combined{collide_hash, copy, combine, combine_in_place};
    auto stored = std::make_shared<std::string>("K");
    expect(combined.add_combine(stored, odds::BigInt{1}).ok(), "seed mutating combine");
    const auto kept = combined.find("k")->data;
    auto incoming = std::make_shared<std::string>("K");
    expect(combined.add_combine(incoming, odds::BigInt{1}).ok(), "mutating add_combine");
    expect(*incoming == "K", "add_combine hook write leaves caller payload");
    expect(*stored == "K" && *kept == "K", "add_combine hook write leaves stored payload");
    expect(combined.find("k") != nullptr && *combined.find("k")->data == "combined",
           "add_combine stores hook result");

    PtrOdds inplace{collide_hash, copy, combine, combine_in_place};
    auto inplace_stored = std::make_shared<std::string>("K");
    expect(inplace.add_combine_in_place(inplace_stored, odds::BigInt{1}).ok(),
           "seed mutating in-place");
    const auto inplace_kept = inplace.find("k")->data;
    auto inplace_incoming = std::make_shared<std::string>("K");
    expect(inplace.add_combine_in_place(inplace_incoming, odds::BigInt{1}).ok(),
           "mutating add_combine_in_place");
    expect(*inplace_incoming == "K", "add_combine_in_place hook write leaves caller payload");
    expect(*inplace_stored == "K" && *inplace_kept == "K",
           "add_combine_in_place hook write leaves stored payload");
    expect(inplace.find("k") != nullptr && *inplace.find("k")->data == "combined",
           "add_combine_in_place stores hook result");

    PtrOdds left{collide_hash, copy, combine, combine_in_place};
    PtrOdds right{collide_hash, copy, combine, combine_in_place};
    expect(left.add_combine(std::make_shared<std::string>("K"), odds::BigInt{1}).ok() &&
               right.add_combine(std::make_shared<std::string>("K"), odds::BigInt{1}).ok(),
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
    expect(merge_inplace.add_combine_in_place(std::make_shared<std::string>("K"), odds::BigInt{1})
                   .ok() &&
               merge_operand.add_combine_in_place(std::make_shared<std::string>("K"), odds::BigInt{1})
                   .ok(),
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
    using ParentOdds = odds::OddsBigInt<Payload, std::string, decltype(parent_hash), decltype(copy),
                                        decltype(combine), decltype(combine_in_place)>;
    std::vector<Payload> child_payloads;
    auto fan = [&child_payloads](const ParentOdds& parent, const ParentOdds::Entry&) {
        auto child = parent.as_reference();
        auto payload = std::make_shared<std::string>("K");
        child_payloads.push_back(payload);
        child.add(payload, odds::BigInt{1});
        return child;
    };
    ParentOdds extended{parent_hash, copy, combine, combine_in_place};
    expect(extended.add(std::make_shared<std::string>("p0"), odds::BigInt{1}).ok() &&
               extended.add(std::make_shared<std::string>("p1"), odds::BigInt{1}).ok(),
           "seed extend_odds combine clone");
    expect(extended.extend_odds(fan, odds::OddsFlags::add_combine).ok(),
           "mutating extend_odds combine");
    expect(child_payloads.size() == 2 && *child_payloads[0] == "K" && *child_payloads[1] == "K",
           "extend_odds combine hook write leaves child payloads");
    expect(extended.find("K") != nullptr && *extended.find("K")->data == "combined",
           "extend_odds combine stores hook result");

    child_payloads.clear();
    ParentOdds extended_inplace{parent_hash, copy, combine, combine_in_place};
    expect(extended_inplace.add(std::make_shared<std::string>("p0"), odds::BigInt{1}).ok() &&
               extended_inplace.add(std::make_shared<std::string>("p1"), odds::BigInt{1}).ok(),
           "seed extend_odds in-place clone");
    expect(extended_inplace.extend_odds(fan, odds::OddsFlags::add_combine_in_place).ok(),
           "mutating extend_odds combine_in_place");
    expect(child_payloads.size() == 2 && *child_payloads[0] == "K" && *child_payloads[1] == "K",
           "extend_odds in-place hook write leaves child payloads");
    expect(extended_inplace.find("K") != nullptr && *extended_inplace.find("K")->data == "combined",
           "extend_odds in-place stores hook result");
}

void test_make_and_zero_weight() {
    auto o = odds::make_bigint<std::string, std::string>(identity_hash);
    expect(o.add("zero", odds::BigInt{}).ok(), "bigint add accepts weight 0");
    expect(o.size() == 1 && o.total().is_zero() && o.find("zero")->weight.is_zero(),
           "zero-weight entry is stored");
}

void test_index_grows() {
    StringOdds o{identity_hash};
    for (int i = 0; i < 32; ++i) {
        expect(o.add("k" + std::to_string(i), odds::BigInt{1}).ok(), "growth insert");
    }
    expect(o.size() == 32 && o.total() == odds::BigInt{32}, "index growth keeps all entries");
    expect(o.find("k31") != nullptr, "lookup after growth");
}

}  // namespace

int main() {
    test_add_entry_and_copy();
    test_combine_paths();
    test_combine_in_place_paths();
    test_combine_clones_pointer_payload();
    test_make_and_zero_weight();
    test_index_grows();
    return finish_tests("bigint add tests");
}
