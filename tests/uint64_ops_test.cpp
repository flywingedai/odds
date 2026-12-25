#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cstdint>
#include <limits>
#include <random>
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

void test_make_and_zero_weight() {
    auto o = odds::make_uint64<std::string, std::string>(identity_hash);
    expect(o.add("zero", 0).ok(), "uint64 add accepts weight 0");
    expect(o.size() == 1 && o.total() == 0, "zero-weight entry is stored");
    expect(o.find("zero") != nullptr && o.find("zero")->weight == 0, "zero-weight lookup");
}

void test_scale_reduce_merge() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2).ok() && o.add("b", 4).ok(), "seed scale");
    expect(o.scale(3).ok(), "scale succeeds");
    expect(o.total() == 18 && o.find("a")->weight == 6 && o.find("b")->weight == 12,
           "scale multiplies weights and total");
    expect(o.scale(1).ok(), "scale(1) succeeds");
    expect(o.size() == 2 && o.total() == 18 && o.find("a")->weight == 6 && o.find("b")->weight == 12,
           "scale(1) leaves entries unchanged");
    o.reduce();
    expect(o.total() == 3 && o.find("a")->weight == 1 && o.find("b")->weight == 2,
           "reduce divides by gcd");
    expect(sum_weights(o) == o.total(), "reduce keeps invariant");

    StringOdds other{identity_hash};
    expect(other.add("b", 5).ok() && other.add("c", 1).ok(), "seed merge operand");
    expect(o.merge(other).ok(), "merge succeeds");
    expect(o.find("b")->weight == 7 && o.find("c")->weight == 1, "merge sums collisions");
    expect(o.total() == 9 && sum_weights(o) == 9, "merge total");
}

void test_scale_zero_clears() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2).ok() && o.add("b", 3).ok(), "seed scale(0)");
    expect(o.scale(0).ok(), "scale(0) succeeds");
    expect(o.size() == 0 && o.total() == 0 && o.entries().empty(), "scale(0) clears entries");
    expect(!o.sample().has_value(), "scale(0) sample is empty");
}

void test_remove_replace() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2).ok() && o.add("b", 3).ok() && o.add("c", 5).ok(), "seed remove");
    const auto removed = o.remove_hash("b");
    expect(removed.status.ok() && removed.mass == 3, "remove_hash returns mass");
    expect(!o.exists_hash("b") && o.total() == 7, "remove_hash updates total");

    StringOdds subset{identity_hash};
    expect(subset.add("a", 1).ok(), "subset key");
    const auto subset_removed = o.remove_subset(subset);
    expect(subset_removed.status.ok() && subset_removed.mass == 2, "remove_subset mass");
    expect(o.size() == 1 && o.find("c")->weight == 5, "remove_subset leaves other keys");

    expect(o.replace_data_with_data("c", "d").ok(), "replace_data_with_data");
    expect(!o.exists_hash("c") && o.find("d") != nullptr && o.find("d")->weight == 5,
           "replace keeps removed mass");
    expect(!o.replace_hash_with_data("missing", "z").ok(), "replace missing key fails");
}

void test_convolve_reduce_before_narrow() {
    auto convolve = [](auto*, const StringEntry& a, const StringEntry& b) {
        return std::vector<StringEntry>{
            odds::make_entry_uint64<std::string, std::string>(a.data + b.data, a.data + b.data, 2),
            odds::make_entry_uint64<std::string, std::string>(a.data + b.data + "z",
                                                             a.data + b.data + "z", 2)};
    };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, odds::NoHook, decltype(convolve)>
        left{identity_hash, {}, {}, {}, convolve};
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, odds::NoHook, decltype(convolve)>
        right{identity_hash, {}, {}, {}, convolve};

    const std::uint64_t half = (std::numeric_limits<std::uint64_t>::max() / 2) + 1;
    expect(left.add("H", half).ok() && right.add("T", 2).ok(), "seed large convolution");
    expect(left.convolve(right).ok(), "convolution reduces before uint64 narrowing");
    expect(left.size() == 2, "two children survive");
    std::uint64_t reduced_sum = 0;
    for (const auto& entry : left.entries()) {
        reduced_sum += entry.weight;
    }
    expect(left.total() == 2 && reduced_sum == 2, "reduced convolution mass");
}

void test_convolve_in_place() {
    using Entry = odds::EntryUint64<std::string, std::string>;
    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        return self->add(a.data + b.data, 1);
    };
    using HookOdds =
        odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, odds::NoHook, decltype(hook)>;

    HookOdds left{identity_hash, {}, {}, {}, {}, hook};
    HookOdds right{identity_hash, {}, {}, {}, {}, hook};
    expect(left.add("H", 1).ok() && right.add("H", 1).ok(), "seed in-place convolution");
    expect(left.convolve_in_place(right).ok(), "in-place convolution succeeds");
    expect(left.size() == 1 && left.find("HH") != nullptr && left.find("H") == nullptr,
           "original keys are gone after in-place convolution");

    HookOdds fold{identity_hash, {}, {}, {}, {}, hook};
    HookOdds first{identity_hash, {}, {}, {}, {}, hook};
    HookOdds second{identity_hash, {}, {}, {}, {}, hook};
    expect(fold.add("A", 1).ok() && first.add("B", 1).ok() && second.add("C", 1).ok(),
           "seed left fold");
    expect(fold.convolve_in_place(first, second).ok(), "left fold of two operands");
    expect(fold.size() == 1 && fold.find("ABC") != nullptr && fold.find("AB") == nullptr,
           "left fold uses the previous convolution result");

    StringOdds missing{identity_hash};
    expect(missing.add("H", 1).ok(), "seed missing hook");
    const auto missing_status = missing.convolve_in_place(missing.copy());
    expect(!missing_status.ok() && missing_status.error == odds::Error::nil_convolve_in_place,
           "missing hook returns nil_convolve_in_place");
    expect(missing.size() == 1 && missing.find("H") != nullptr, "missing hook leaves state");

    const auto empty_status = left.convolve_in_place();
    expect(!empty_status.ok() && empty_status.error == odds::Error::empty_operands,
           "empty operands returns empty_operands");

    auto fail_hook = [](auto* self, const Entry&, const Entry&) -> odds::Status {
        const odds::Status first = self->add("bad", ~std::uint64_t{0});
        if (!first) {
            return first;
        }
        return self->add("bad", 1);
    };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, odds::NoHook, odds::NoHook, decltype(fail_hook)>
        failing{identity_hash, {}, {}, {}, {}, fail_hook};
    expect(failing.add("H", 1).ok(), "seed failed mutation");
    auto operand = failing.as_reference();
    expect(operand.add("H", 1).ok(), "seed failed mutation operand");
    const auto fail_status = failing.convolve_in_place(operand);
    expect(!fail_status.ok() && fail_status.error == odds::Error::uint64_overflow,
           "failed hook write fails the call");
    expect(failing.size() == 1 && failing.find("H") != nullptr && failing.total() == 1,
           "failed mutation leaves original state");
}

void test_extend_and_sample() {
    StringOdds o{identity_hash};
    expect(o.add("ab", 2).ok() && o.add("cd", 2).ok(), "seed extend");
    expect(o.extend([](const StringEntry& entry) { return entry.data.substr(0, 1); }).ok(),
           "extend maps payloads");
    expect(o.exists_hash("a") && o.exists_hash("c") && o.size() == 2, "extend rehashes");

    std::mt19937_64 rng{1};
    const auto drawn = o.sample(rng);
    expect(drawn.has_value(), "seeded sample returns an entry");
    expect(drawn->data == "a" || drawn->data == "c", "sample draws a live payload");
}

void test_update_hashes_and_conditions() {
    StringOdds o{identity_hash};
    expect(o.add("keep", 2).ok() && o.add("drop", 3).ok(), "seed conditions");
    expect(o.condition_weight([](const StringEntry& e) { return e.data == "drop"; }) == 3,
           "condition_weight sums matches");
    o.remove_condition([](const StringEntry& e) { return e.data == "drop"; });
    expect(o.size() == 1 && o.total() == 2, "remove_condition drops matches");

    StringOdds stale{identity_hash};
    expect(stale.add_entry(odds::make_entry_uint64<std::string, std::string>("old", "new", 4)).ok(),
           "insert stale hash");
    expect(stale.update_hashes().ok(), "update_hashes succeeds");
    expect(stale.exists_hash("new") && !stale.exists_hash("old"), "update_hashes rekeys");
}

void test_custom_key_hash() {
    struct Key {
        int value = 0;
        bool operator==(const Key& other) const { return value == other.value; }
    };
    struct KeyHash {
        std::size_t operator()(const Key& key) const { return static_cast<std::size_t>(key.value); }
    };
    auto hash = [](int data) { return Key{data}; };
    odds::OddsUint64<int, Key, decltype(hash), odds::IdentityCopy, odds::NoHook, odds::NoHook,
                     odds::NoHook, odds::NoHook, odds::DefaultDisplay, KeyHash>
        o{hash, {}, {}, {}, {}, {}, {}, KeyHash{}};
    expect(o.add(7, 3).ok(), "custom hasher insert");
    expect(o.find(Key{7}) != nullptr && o.find(Key{7})->weight == 3, "custom hasher lookup");
}

}  // namespace

int main() {
    test_make_and_zero_weight();
    test_scale_reduce_merge();
    test_scale_zero_clears();
    test_remove_replace();
    test_convolve_reduce_before_narrow();
    test_convolve_in_place();
    test_extend_and_sample();
    test_update_hashes_and_conditions();
    test_custom_key_hash();
    return finish_tests("uint64 ops tests");
}
