#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cstdint>
#include <limits>
#include <memory>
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

void test_add_odds_rescale_and_replace() {
    StringOdds o{identity_hash};
    expect(o.add("a", 1).ok(), "seed uint64 add_odds receiver");
    StringOdds extra{identity_hash};
    expect(extra.add("x", 2).ok() && extra.add("y", 2).ok(), "seed uint64 add_odds other");
    expect(o.add_odds(extra, 2).ok(), "uint64 add_odds succeeds");
    expect(o.total() == 6, "uint64 add_odds total is 6");
    expect(o.find("a") != nullptr && o.find("a")->weight == 2, "uint64 add_odds rescales a to 2");
    expect(o.find("x") != nullptr && o.find("x")->weight == 2 && o.find("y") != nullptr &&
               o.find("y")->weight == 2,
           "uint64 add_odds injects scaled other");
    expect(sum_weights(o) == o.total(), "uint64 add_odds keeps total invariant");

    StringOdds replaced{identity_hash};
    expect(replaced.add("a", 1).ok() && replaced.add("b", 1).ok(), "seed uint64 replace");
    StringOdds replacement{identity_hash};
    expect(replacement.add("x", 1).ok() && replacement.add("y", 1).ok(),
           "seed uint64 replacement");
    expect(replaced.replace_hash_with_odds("a", replacement).ok(), "uint64 replace succeeds");
    expect(replaced.total() == 4, "uint64 replace total is 4");
    expect(replaced.find("b") != nullptr && replaced.find("b")->weight == 2,
           "uint64 replace rescales surviving b to 2");
    expect(!replaced.exists_hash("a") && replaced.exists_hash("x") && replaced.exists_hash("y"),
           "uint64 replace swaps a for the replacement keys");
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

void test_non_default_constructible_key() {
    struct Key {
        int v;
        explicit Key(int x) : v(x) {}
        bool operator==(const Key& other) const { return v == other.v; }
    };
    struct KeyHash {
        std::size_t operator()(const Key& key) const { return static_cast<std::size_t>(key.v); }
    };
    auto hash = [](int data) { return Key{data}; };
    odds::OddsUint64<int, Key, decltype(hash), odds::IdentityCopy, odds::NoHook, odds::NoHook,
                     odds::NoHook, odds::NoHook, odds::DefaultDisplay, KeyHash>
        o{hash, {}, {}, {}, {}, {}, {}, KeyHash{}};

    for (int i = 0; i < 20; ++i) {
        expect(o.add(i, static_cast<std::uint64_t>(i + 1)).ok(), "non-default key insert");
    }
    expect(o.size() == 20, "non-default key grow keeps size");
    for (int i = 0; i < 20; ++i) {
        const auto* entry = o.find(Key{i});
        expect(entry != nullptr && entry->weight == static_cast<std::uint64_t>(i + 1),
               "non-default key lookup after grow");
    }

    expect(o.remove_hash(Key{3}).status.ok() && o.find(Key{3}) == nullptr, "non-default key erase");
    expect(o.remove_hash(Key{11}).status.ok() && o.find(Key{11}) == nullptr,
           "non-default key erase after grow");
    expect(o.size() == 18, "non-default key size after erase");
    for (int i = 0; i < 20; ++i) {
        if (i == 3 || i == 11) {
            continue;
        }
        const auto* entry = o.find(Key{i});
        expect(entry != nullptr && entry->weight == static_cast<std::uint64_t>(i + 1),
               "non-default key remaining lookup");
    }
}

void test_copyfn_snapshots_detach_pointer_payload() {
    using Payload = std::shared_ptr<std::string>;
    using Entry = odds::EntryUint64<Payload, std::string>;
    auto hash = [](const Payload& p) { return *p; };
    int clones = 0;
    auto copy = [&clones](const Payload& p) {
        ++clones;
        return std::make_shared<std::string>(*p);
    };
    auto mutate_map = [](const Entry& entry) {
        *entry.data += "!";
        return entry.data;
    };

    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy)> extended{hash, copy};
    expect(extended.add(std::make_shared<std::string>("v"), 1).ok(), "seed extend clone");
    const auto kept_extend = extended.find("v")->data;
    expect(extended.extend(mutate_map).ok(), "extend with mutating mapper");
    expect(*kept_extend == "v", "extend mapper write leaves stored payload");

    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy)> parallel{hash, copy};
    expect(parallel.add(std::make_shared<std::string>("a"), 1).ok() &&
               parallel.add(std::make_shared<std::string>("b"), 1).ok(),
           "seed extend_parallel clone");
    const auto kept_a = parallel.find("a")->data;
    const auto kept_b = parallel.find("b")->data;
    expect(parallel.extend_parallel(mutate_map, 2).ok(), "extend_parallel with mutating mapper");
    expect(*kept_a == "a" && *kept_b == "b", "extend_parallel mapper write leaves stored payload");

    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return self->add(std::make_shared<std::string>("C"), 1);
    };
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, odds::NoHook, decltype(hook)>
        left{hash, copy, {}, {}, {}, hook};
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, odds::NoHook, decltype(hook)>
        right{hash, copy, {}, {}, {}, hook};
    expect(left.add(std::make_shared<std::string>("L"), 1).ok() &&
               right.add(std::make_shared<std::string>("R"), 1).ok(),
           "seed convolve_in_place clone");
    const auto kept_left = left.find("L")->data;
    const auto kept_right = right.find("R")->data;
    clones = 0;
    expect(left.convolve_in_place(right).ok(), "convolve_in_place with mutating hook");
    expect(*kept_left == "L", "convolve_in_place snapshot write leaves original payload");
    expect(*kept_right == "R", "convolve_in_place hook write leaves operand payload");
    expect(clones >= 3, "convolve_in_place snapshot clones through CopyFn");

    auto convolve = [](auto*, const Entry& a, const Entry& b) {
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return std::vector<Entry>{odds::make_entry_uint64<Payload, std::string>(
            std::string("C"), std::make_shared<std::string>("C"), 1)};
    };
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, decltype(convolve)>
        alloc_left{hash, copy, {}, {}, convolve};
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, decltype(convolve)>
        alloc_right{hash, copy, {}, {}, convolve};
    expect(alloc_left.add(std::make_shared<std::string>("L"), 1).ok() &&
               alloc_right.add(std::make_shared<std::string>("R"), 1).ok(),
           "seed convolve clone");
    const auto kept_alloc_left = alloc_left.find("L")->data;
    const auto kept_alloc_right = alloc_right.find("R")->data;
    expect(alloc_left.convolve(alloc_right).ok(), "convolve with mutating hook");
    expect(*kept_alloc_left == "L", "convolve hook write leaves receiver payload");
    expect(*kept_alloc_right == "R", "convolve hook write leaves operand payload");

    std::vector<std::string> seen_inplace;
    auto pair_hook = [&seen_inplace](auto* self, const Entry& a, const Entry& b) {
        seen_inplace.push_back(*a.data + *b.data);
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return self->add(std::make_shared<std::string>("C"), 1);
    };
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, odds::NoHook, decltype(pair_hook)>
        pair_left{hash, copy, {}, {}, {}, pair_hook};
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, odds::NoHook, decltype(pair_hook)>
        pair_right{hash, copy, {}, {}, {}, pair_hook};
    expect(pair_left.add(std::make_shared<std::string>("L"), 1).ok() &&
               pair_right.add(std::make_shared<std::string>("R1"), 1).ok() &&
               pair_right.add(std::make_shared<std::string>("R2"), 1).ok(),
           "seed convolve_in_place later-pair clone");
    expect(pair_left.convolve_in_place(pair_right).ok(),
           "convolve_in_place later-pair mutating hook");
    expect(seen_inplace.size() == 2 &&
               ((seen_inplace[0] == "LR1" && seen_inplace[1] == "LR2") ||
                (seen_inplace[0] == "LR2" && seen_inplace[1] == "LR1")),
           "convolve_in_place hook write leaves later pair payloads");

    std::vector<std::string> seen_alloc;
    auto pair_convolve = [&seen_alloc](auto*, const Entry& a, const Entry& b) {
        seen_alloc.push_back(*a.data + *b.data);
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return std::vector<Entry>{odds::make_entry_uint64<Payload, std::string>(
            std::string("C"), std::make_shared<std::string>("C"), 1)};
    };
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, decltype(pair_convolve)>
        pair_alloc_left{hash, copy, {}, {}, pair_convolve};
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, decltype(pair_convolve)>
        pair_alloc_right{hash, copy, {}, {}, pair_convolve};
    expect(pair_alloc_left.add(std::make_shared<std::string>("L"), 1).ok() &&
               pair_alloc_right.add(std::make_shared<std::string>("R1"), 1).ok() &&
               pair_alloc_right.add(std::make_shared<std::string>("R2"), 1).ok(),
           "seed convolve later-pair clone");
    expect(pair_alloc_left.convolve(pair_alloc_right).ok(), "convolve later-pair mutating hook");
    expect(seen_alloc.size() == 2 &&
               ((seen_alloc[0] == "LR1" && seen_alloc[1] == "LR2") ||
                (seen_alloc[0] == "LR2" && seen_alloc[1] == "LR1")),
           "convolve hook write leaves later pair payloads");
}

void test_empty_convolution() {
    auto convolve = [](auto*, const StringEntry& a, const StringEntry& b) {
        return std::vector<StringEntry>{
            odds::make_entry_uint64<std::string, std::string>(a.data + b.data, a.data + b.data, 1)};
    };
    using AllocOdds =
        odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, decltype(convolve)>;
    auto hook = [](auto* self, const StringEntry& a, const StringEntry& b) {
        return self->add(a.data + b.data, 1);
    };
    using HookOdds =
        odds::OddsUint64<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, odds::NoHook, decltype(hook)>;

    AllocOdds empty_left{identity_hash, {}, {}, {}, convolve};
    AllocOdds right{identity_hash, {}, {}, {}, convolve};
    expect(right.add("T", 1).ok(), "seed empty-left operand");
    const auto empty_left_status = empty_left.convolve(right);
    expect(!empty_left_status.ok() && empty_left_status.error == odds::Error::zero_total,
           "empty left convolve returns zero_total");
    expect(empty_left.size() == 0 && empty_left.total() == 0, "empty left convolve leaves state");

    AllocOdds left{identity_hash, {}, {}, {}, convolve};
    AllocOdds empty_right{identity_hash, {}, {}, {}, convolve};
    expect(left.add("H", 1).ok(), "seed empty-right receiver");
    const auto empty_right_status = left.convolve(empty_right);
    expect(!empty_right_status.ok() && empty_right_status.error == odds::Error::zero_total,
           "empty operand convolve returns zero_total");
    expect(left.size() == 1 && left.find("H") != nullptr && left.total() == 1,
           "empty operand convolve leaves state");

    AllocOdds zero_left{identity_hash, {}, {}, {}, convolve};
    expect(zero_left.add("Z", 0).ok(), "seed zero-total receiver");
    const auto zero_left_status = zero_left.convolve(right);
    expect(!zero_left_status.ok() && zero_left_status.error == odds::Error::zero_total,
           "zero-total receiver convolve returns zero_total");
    expect(zero_left.size() == 1 && zero_left.total() == 0, "zero-total receiver leaves state");

    AllocOdds zero_right{identity_hash, {}, {}, {}, convolve};
    expect(zero_right.add("Z", 0).ok(), "seed zero-total operand");
    const auto zero_right_status = left.convolve(zero_right);
    expect(!zero_right_status.ok() && zero_right_status.error == odds::Error::zero_total,
           "zero-total operand convolve returns zero_total");
    expect(left.size() == 1 && left.find("H") != nullptr && left.total() == 1,
           "zero-total operand leaves state");

    AllocOdds fold = left.copy();
    const auto fold_status = fold.convolve(right, empty_right);
    expect(!fold_status.ok() && fold_status.error == odds::Error::zero_total,
           "left fold with empty operand returns zero_total");
    expect(fold.size() == 1 && fold.find("H") != nullptr && fold.total() == 1,
           "left fold empty operand leaves state");

    const auto no_operands = left.convolve();
    expect(!no_operands.ok() && no_operands.error == odds::Error::empty_operands,
           "convolve with no operands returns empty_operands");

    StringOdds missing{identity_hash};
    StringOdds missing_right{identity_hash};
    expect(missing_right.add("T", 1).ok(), "seed missing-hook operand");
    const auto missing_empty = missing.convolve(missing_right);
    expect(!missing_empty.ok() && missing_empty.error == odds::Error::nil_convolve_function,
           "missing hook is checked before zero_total");
    const auto missing_none = missing.convolve();
    expect(!missing_none.ok() && missing_none.error == odds::Error::empty_operands,
           "empty operands is checked before missing hook");

    HookOdds inplace_empty{identity_hash, {}, {}, {}, {}, hook};
    HookOdds inplace_right{identity_hash, {}, {}, {}, {}, hook};
    expect(inplace_right.add("T", 1).ok(), "seed in-place empty-left operand");
    const auto inplace_empty_status = inplace_empty.convolve_in_place(inplace_right);
    expect(!inplace_empty_status.ok() && inplace_empty_status.error == odds::Error::zero_total,
           "empty left convolve_in_place returns zero_total");
    expect(inplace_empty.size() == 0 && inplace_empty.total() == 0,
           "empty left convolve_in_place leaves state");

    HookOdds inplace_left{identity_hash, {}, {}, {}, {}, hook};
    HookOdds inplace_zero{identity_hash, {}, {}, {}, {}, hook};
    expect(inplace_left.add("H", 1).ok() && inplace_zero.add("Z", 0).ok(),
           "seed in-place zero-total operand");
    const auto inplace_zero_status = inplace_left.convolve_in_place(inplace_zero);
    expect(!inplace_zero_status.ok() && inplace_zero_status.error == odds::Error::zero_total,
           "zero-total operand convolve_in_place returns zero_total");
    expect(inplace_left.size() == 1 && inplace_left.find("H") != nullptr &&
               inplace_left.total() == 1,
           "zero-total operand convolve_in_place leaves state");

    StringOdds missing_inplace{identity_hash};
    expect(missing_inplace.add("H", 1).ok(), "seed missing in-place hook");
    const auto missing_inplace_status = missing_inplace.convolve_in_place(missing_inplace.copy());
    expect(!missing_inplace_status.ok() &&
               missing_inplace_status.error == odds::Error::nil_convolve_in_place,
           "missing in-place hook is checked before zero_total");
}

}  // namespace

int main() {
    test_make_and_zero_weight();
    test_scale_reduce_merge();
    test_scale_zero_clears();
    test_remove_replace();
    test_add_odds_rescale_and_replace();
    test_convolve_reduce_before_narrow();
    test_convolve_in_place();
    test_empty_convolution();
    test_extend_and_sample();
    test_update_hashes_and_conditions();
    test_custom_key_hash();
    test_non_default_constructible_key();
    test_copyfn_snapshots_detach_pointer_payload();
    return finish_tests("uint64 ops tests");
}
