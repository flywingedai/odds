#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <memory>
#include <string>
#include <vector>

namespace {

auto identity_hash = [](const std::string& s) { return s; };

using StringOdds = odds::OddsBigInt<std::string, std::string, decltype(identity_hash)>;

odds::BigInt sum_weights(const StringOdds& o) {
    odds::BigInt sum;
    for (const auto& entry : o.entries()) {
        sum += entry.weight;
    }
    return sum;
}

void test_add_and_reduce() {
    StringOdds o{identity_hash};
    expect(o.add("a", odds::BigInt{4}).ok(), "bigint add succeeds");
    expect(o.add("a", odds::BigInt{2}).ok(), "bigint collision add");
    expect(o.total() == odds::BigInt{6} && sum_weights(o) == o.total(), "bigint total invariant");
    expect(o.add("b", odds::BigInt{4}).ok(), "second key");
    o.reduce();
    expect(o.total() == odds::BigInt{5}, "gcd reduce divides total");
    const auto* a = o.find("a");
    const auto* b = o.find("b");
    expect(a != nullptr && a->weight == odds::BigInt{3}, "gcd reduce first weight");
    expect(b != nullptr && b->weight == odds::BigInt{2}, "gcd reduce second weight");
}

void test_scale_zero_and_one() {
    StringOdds o{identity_hash};
    expect(o.add("a", odds::BigInt{2}).ok() && o.add("b", odds::BigInt{3}).ok(),
           "seed bigint scale");
    expect(o.scale(odds::BigInt{1}).ok(), "bigint scale(1) succeeds");
    expect(o.size() == 2 && o.total() == odds::BigInt{5} &&
               o.find("a")->weight == odds::BigInt{2} && o.find("b")->weight == odds::BigInt{3},
           "bigint scale(1) leaves entries unchanged");
    expect(o.scale(odds::BigInt{0}).ok(), "bigint scale(0) succeeds");
    expect(o.size() == 0 && o.total().is_zero() && o.entries().empty(), "bigint scale(0) clears");
    expect(!o.sample().has_value(), "bigint scale(0) sample is empty");
}

void test_large_weight_and_add_odds() {
    StringOdds o{identity_hash};
    odds::BigInt huge{1};
    huge *= 1ull << 63;
    huge *= 4;  // 2^65
    expect(o.add("wide", huge).ok(), "weight beyond uint64");
    expect(o.total() == huge, "large total stored");

    StringOdds extra{identity_hash};
    expect(extra.add("x", odds::BigInt{2}).ok() && extra.add("y", odds::BigInt{2}).ok(),
           "seed injected bigint odds");
    expect(o.add_odds(extra, odds::BigInt{2}).ok(), "bigint add_odds");
    expect(o.exists_hash("x") && o.exists_hash("y"), "injected keys present");
}

void test_add_odds_rescale_and_replace() {
    StringOdds o{identity_hash};
    expect(o.add("a", odds::BigInt{1}).ok(), "seed bigint add_odds receiver");
    StringOdds extra{identity_hash};
    expect(extra.add("x", odds::BigInt{2}).ok() && extra.add("y", odds::BigInt{2}).ok(),
           "seed bigint add_odds other");
    expect(o.add_odds(extra, odds::BigInt{2}).ok(), "bigint add_odds rescale succeeds");
    expect(o.total() == odds::BigInt{6}, "bigint add_odds total is 6");
    expect(o.find("a") != nullptr && o.find("a")->weight == odds::BigInt{2},
           "bigint add_odds rescales a to 2");
    expect(o.find("x") != nullptr && o.find("x")->weight == odds::BigInt{2} &&
               o.find("y") != nullptr && o.find("y")->weight == odds::BigInt{2},
           "bigint add_odds injects scaled other");
    expect(sum_weights(o) == o.total(), "bigint add_odds keeps total invariant");

    StringOdds replaced{identity_hash};
    expect(replaced.add("a", odds::BigInt{1}).ok() && replaced.add("b", odds::BigInt{1}).ok(),
           "seed bigint replace");
    StringOdds replacement{identity_hash};
    expect(replacement.add("x", odds::BigInt{1}).ok() && replacement.add("y", odds::BigInt{1}).ok(),
           "seed bigint replacement");
    expect(replaced.replace_hash_with_odds("a", replacement).ok(), "bigint replace succeeds");
    expect(replaced.total() == odds::BigInt{4}, "bigint replace total is 4");
    expect(replaced.find("b") != nullptr && replaced.find("b")->weight == odds::BigInt{2},
           "bigint replace rescales surviving b to 2");
    expect(!replaced.exists_hash("a") && replaced.exists_hash("x") && replaced.exists_hash("y"),
           "bigint replace swaps a for the replacement keys");
}

void test_convolve_and_sample() {
    auto convolve = [](auto*, const StringOdds::Entry& a, const StringOdds::Entry& b) {
        return std::vector<StringOdds::Entry>{odds::make_entry_bigint<std::string, std::string>(
            a.data + b.data, a.data + b.data, odds::BigInt{1})};
    };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, odds::NoHook, decltype(convolve)>
        left{identity_hash, {}, {}, {}, convolve};
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, odds::NoHook, decltype(convolve)>
        right{identity_hash, {}, {}, {}, convolve};
    expect(left.add("H", odds::BigInt{1}).ok() && left.add("T", odds::BigInt{1}).ok(), "left coin");
    expect(right.add("H", odds::BigInt{1}).ok() && right.add("T", odds::BigInt{1}).ok(),
           "right coin");
    expect(left.convolve(right).ok(), "bigint convolve");
    expect(left.size() == 4, "HH HT TH TT outcomes");
    expect(left.total() == odds::BigInt{4}, "convolve then gcd reduce");
    const auto drawn = left.sample();
    expect(drawn.has_value(), "bigint sample returns an entry");
}

void test_convolve_in_place() {
    using Entry = StringOdds::Entry;
    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        return self->add(a.data + b.data, odds::BigInt{1});
    };
    using HookOdds =
        odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, odds::NoHook, decltype(hook)>;

    HookOdds left{identity_hash, {}, {}, {}, {}, hook};
    HookOdds right{identity_hash, {}, {}, {}, {}, hook};
    expect(left.add("H", odds::BigInt{1}).ok() && right.add("H", odds::BigInt{1}).ok(),
           "seed in-place convolution");
    expect(left.convolve_in_place(right).ok(), "in-place convolution succeeds");
    expect(left.size() == 1 && left.find("HH") != nullptr && left.find("H") == nullptr,
           "original keys are gone after in-place convolution");

    HookOdds fold{identity_hash, {}, {}, {}, {}, hook};
    HookOdds first{identity_hash, {}, {}, {}, {}, hook};
    HookOdds second{identity_hash, {}, {}, {}, {}, hook};
    expect(fold.add("A", odds::BigInt{1}).ok() && first.add("B", odds::BigInt{1}).ok() &&
               second.add("C", odds::BigInt{1}).ok(),
           "seed left fold");
    expect(fold.convolve_in_place(first, second).ok(), "left fold of two operands");
    expect(fold.size() == 1 && fold.find("ABC") != nullptr && fold.find("AB") == nullptr,
           "left fold uses the previous convolution result");

    StringOdds missing{identity_hash};
    expect(missing.add("H", odds::BigInt{1}).ok(), "seed missing hook");
    const auto missing_status = missing.convolve_in_place(missing.copy());
    expect(!missing_status.ok() && missing_status.error == odds::Error::nil_convolve_in_place,
           "missing hook returns nil_convolve_in_place");
    expect(missing.size() == 1 && missing.find("H") != nullptr, "missing hook leaves state");

    const auto empty_status = left.convolve_in_place();
    expect(!empty_status.ok() && empty_status.error == odds::Error::empty_operands,
           "empty operands returns empty_operands");

    auto fail_hook = [](auto*, const Entry&, const Entry&) {
        return odds::Status{odds::Error::invalid_argument};
    };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, odds::NoHook, odds::NoHook, decltype(fail_hook)>
        failing{identity_hash, {}, {}, {}, {}, fail_hook};
    expect(failing.add("H", odds::BigInt{1}).ok(), "seed failed mutation");
    auto operand = failing.as_reference();
    expect(operand.add("H", odds::BigInt{1}).ok(), "seed failed mutation operand");
    const auto fail_status = failing.convolve_in_place(operand);
    expect(!fail_status.ok() && fail_status.error == odds::Error::invalid_argument,
           "failed hook write fails the call");
    expect(failing.size() == 1 && failing.find("H") != nullptr &&
               failing.total() == odds::BigInt{1},
           "failed mutation leaves original state");
}

void test_copyfn_clones_pointer_payload() {
    using Payload = std::shared_ptr<std::string>;
    using Entry = odds::EntryBigInt<Payload, std::string>;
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

    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy)> o{hash, copy};
    expect(o.add(std::make_shared<std::string>("v"), odds::BigInt{1}).ok(), "bigint pointer add");
    auto copied = o;
    expect(copied.find("v") != nullptr && o.find("v") != nullptr &&
               copied.find("v")->data.get() != o.find("v")->data.get(),
           "bigint implicit copy detaches pointer payload");
    *copied.find("v")->data = "changed";
    expect(*o.find("v")->data == "v", "bigint mutating implicit copy leaves original");

    auto assigned = o.as_reference();
    assigned = o;
    const auto* original = o.find("v");
    const auto* assigned_entry = assigned.find("v");
    expect(assigned_entry != nullptr && assigned_entry->data && original != nullptr &&
               assigned_entry->data.get() != original->data.get(),
           "bigint copy assignment detaches pointer payload");
    *assigned_entry->data = "assigned";
    expect(*original->data == "v", "bigint mutating assigned copy leaves original");

    const auto kept_extend = o.find("v")->data;
    expect(o.extend(mutate_map).ok(), "bigint extend with mutating mapper");
    expect(*kept_extend == "v", "bigint extend mapper write leaves stored payload");

    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy)> parallel{hash, copy};
    expect(parallel.add(std::make_shared<std::string>("a"), odds::BigInt{1}).ok() &&
               parallel.add(std::make_shared<std::string>("b"), odds::BigInt{1}).ok(),
           "seed bigint extend_parallel clone");
    const auto kept_a = parallel.find("a")->data;
    const auto kept_b = parallel.find("b")->data;
    expect(parallel.extend_parallel(mutate_map, 2).ok(), "bigint extend_parallel mutating mapper");
    expect(*kept_a == "a" && *kept_b == "b",
           "bigint extend_parallel mapper write leaves stored payload");

    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return self->add(std::make_shared<std::string>("C"), odds::BigInt{1});
    };
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, odds::NoHook, decltype(hook)>
        left{hash, copy, {}, {}, {}, hook};
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, odds::NoHook, decltype(hook)>
        right{hash, copy, {}, {}, {}, hook};
    expect(left.add(std::make_shared<std::string>("L"), odds::BigInt{1}).ok() &&
               right.add(std::make_shared<std::string>("R"), odds::BigInt{1}).ok(),
           "seed bigint convolve_in_place clone");
    const auto kept_left = left.find("L")->data;
    const auto kept_right = right.find("R")->data;
    clones = 0;
    expect(left.convolve_in_place(right).ok(), "bigint convolve_in_place mutating hook");
    expect(*kept_left == "L", "bigint convolve_in_place snapshot write leaves original payload");
    expect(*kept_right == "R", "bigint convolve_in_place hook write leaves operand payload");
    expect(clones >= 3, "bigint convolve_in_place snapshot clones through CopyFn");

    auto convolve = [](auto*, const Entry& a, const Entry& b) {
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return std::vector<Entry>{odds::make_entry_bigint<Payload, std::string>(
            std::string("C"), std::make_shared<std::string>("C"), odds::BigInt{1})};
    };
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, decltype(convolve)>
        alloc_left{hash, copy, {}, {}, convolve};
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, decltype(convolve)>
        alloc_right{hash, copy, {}, {}, convolve};
    expect(alloc_left.add(std::make_shared<std::string>("L"), odds::BigInt{1}).ok() &&
               alloc_right.add(std::make_shared<std::string>("R"), odds::BigInt{1}).ok(),
           "seed bigint convolve clone");
    const auto kept_alloc_left = alloc_left.find("L")->data;
    const auto kept_alloc_right = alloc_right.find("R")->data;
    expect(alloc_left.convolve(alloc_right).ok(), "bigint convolve mutating hook");
    expect(*kept_alloc_left == "L", "bigint convolve hook write leaves receiver payload");
    expect(*kept_alloc_right == "R", "bigint convolve hook write leaves operand payload");

    std::vector<std::string> seen_inplace;
    auto pair_hook = [&seen_inplace](auto* self, const Entry& a, const Entry& b) {
        seen_inplace.push_back(*a.data + *b.data);
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return self->add(std::make_shared<std::string>("C"), odds::BigInt{1});
    };
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, odds::NoHook, decltype(pair_hook)>
        pair_left{hash, copy, {}, {}, {}, pair_hook};
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, odds::NoHook, decltype(pair_hook)>
        pair_right{hash, copy, {}, {}, {}, pair_hook};
    expect(pair_left.add(std::make_shared<std::string>("L"), odds::BigInt{1}).ok() &&
               pair_right.add(std::make_shared<std::string>("R1"), odds::BigInt{1}).ok() &&
               pair_right.add(std::make_shared<std::string>("R2"), odds::BigInt{1}).ok(),
           "seed bigint convolve_in_place later-pair clone");
    expect(pair_left.convolve_in_place(pair_right).ok(),
           "bigint convolve_in_place later-pair mutating hook");
    expect(seen_inplace.size() == 2 &&
               ((seen_inplace[0] == "LR1" && seen_inplace[1] == "LR2") ||
                (seen_inplace[0] == "LR2" && seen_inplace[1] == "LR1")),
           "bigint convolve_in_place hook write leaves later pair payloads");

    std::vector<std::string> seen_alloc;
    auto pair_convolve = [&seen_alloc](auto*, const Entry& a, const Entry& b) {
        seen_alloc.push_back(*a.data + *b.data);
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return std::vector<Entry>{odds::make_entry_bigint<Payload, std::string>(
            std::string("C"), std::make_shared<std::string>("C"), odds::BigInt{1})};
    };
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, decltype(pair_convolve)>
        pair_alloc_left{hash, copy, {}, {}, pair_convolve};
    odds::OddsBigInt<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                     odds::NoHook, decltype(pair_convolve)>
        pair_alloc_right{hash, copy, {}, {}, pair_convolve};
    expect(pair_alloc_left.add(std::make_shared<std::string>("L"), odds::BigInt{1}).ok() &&
               pair_alloc_right.add(std::make_shared<std::string>("R1"), odds::BigInt{1}).ok() &&
               pair_alloc_right.add(std::make_shared<std::string>("R2"), odds::BigInt{1}).ok(),
           "seed bigint convolve later-pair clone");
    expect(pair_alloc_left.convolve(pair_alloc_right).ok(),
           "bigint convolve later-pair mutating hook");
    expect(seen_alloc.size() == 2 &&
               ((seen_alloc[0] == "LR1" && seen_alloc[1] == "LR2") ||
                (seen_alloc[0] == "LR2" && seen_alloc[1] == "LR1")),
           "bigint convolve hook write leaves later pair payloads");
}

void test_empty_convolution() {
    using Entry = StringOdds::Entry;
    auto convolve = [](auto*, const Entry& a, const Entry& b) {
        return std::vector<Entry>{odds::make_entry_bigint<std::string, std::string>(
            a.data + b.data, a.data + b.data, odds::BigInt{1})};
    };
    using AllocOdds =
        odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, decltype(convolve)>;
    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        return self->add(a.data + b.data, odds::BigInt{1});
    };
    using HookOdds =
        odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, odds::NoHook, decltype(hook)>;

    AllocOdds empty_left{identity_hash, {}, {}, {}, convolve};
    AllocOdds right{identity_hash, {}, {}, {}, convolve};
    expect(right.add("T", odds::BigInt{1}).ok(), "seed empty-left operand");
    const auto empty_left_status = empty_left.convolve(right);
    expect(!empty_left_status.ok() && empty_left_status.error == odds::Error::zero_total,
           "empty left convolve returns zero_total");
    expect(empty_left.size() == 0 && empty_left.total().is_zero(),
           "empty left convolve leaves state");

    AllocOdds left{identity_hash, {}, {}, {}, convolve};
    AllocOdds empty_right{identity_hash, {}, {}, {}, convolve};
    expect(left.add("H", odds::BigInt{1}).ok(), "seed empty-right receiver");
    const auto empty_right_status = left.convolve(empty_right);
    expect(!empty_right_status.ok() && empty_right_status.error == odds::Error::zero_total,
           "empty operand convolve returns zero_total");
    expect(left.size() == 1 && left.find("H") != nullptr && left.total() == odds::BigInt{1},
           "empty operand convolve leaves state");

    AllocOdds zero_left{identity_hash, {}, {}, {}, convolve};
    expect(zero_left.add("Z", odds::BigInt{0}).ok(), "seed zero-total receiver");
    const auto zero_left_status = zero_left.convolve(right);
    expect(!zero_left_status.ok() && zero_left_status.error == odds::Error::zero_total,
           "zero-total receiver convolve returns zero_total");
    expect(zero_left.size() == 1 && zero_left.total().is_zero(),
           "zero-total receiver leaves state");

    AllocOdds zero_right{identity_hash, {}, {}, {}, convolve};
    expect(zero_right.add("Z", odds::BigInt{0}).ok(), "seed zero-total operand");
    const auto zero_right_status = left.convolve(zero_right);
    expect(!zero_right_status.ok() && zero_right_status.error == odds::Error::zero_total,
           "zero-total operand convolve returns zero_total");
    expect(left.size() == 1 && left.find("H") != nullptr && left.total() == odds::BigInt{1},
           "zero-total operand leaves state");

    AllocOdds fold = left.copy();
    const auto fold_status = fold.convolve(right, empty_right);
    expect(!fold_status.ok() && fold_status.error == odds::Error::zero_total,
           "left fold with empty operand returns zero_total");
    expect(fold.size() == 1 && fold.find("H") != nullptr && fold.total() == odds::BigInt{1},
           "left fold empty operand leaves state");

    const auto no_operands = left.convolve();
    expect(!no_operands.ok() && no_operands.error == odds::Error::empty_operands,
           "convolve with no operands returns empty_operands");

    StringOdds missing{identity_hash};
    StringOdds missing_right{identity_hash};
    expect(missing_right.add("T", odds::BigInt{1}).ok(), "seed missing-hook operand");
    const auto missing_empty = missing.convolve(missing_right);
    expect(!missing_empty.ok() && missing_empty.error == odds::Error::nil_convolve_function,
           "missing hook is checked before zero_total");
    const auto missing_none = missing.convolve();
    expect(!missing_none.ok() && missing_none.error == odds::Error::empty_operands,
           "empty operands is checked before missing hook");

    HookOdds inplace_empty{identity_hash, {}, {}, {}, {}, hook};
    HookOdds inplace_right{identity_hash, {}, {}, {}, {}, hook};
    expect(inplace_right.add("T", odds::BigInt{1}).ok(), "seed in-place empty-left operand");
    const auto inplace_empty_status = inplace_empty.convolve_in_place(inplace_right);
    expect(!inplace_empty_status.ok() && inplace_empty_status.error == odds::Error::zero_total,
           "empty left convolve_in_place returns zero_total");
    expect(inplace_empty.size() == 0 && inplace_empty.total().is_zero(),
           "empty left convolve_in_place leaves state");

    HookOdds inplace_left{identity_hash, {}, {}, {}, {}, hook};
    HookOdds inplace_zero{identity_hash, {}, {}, {}, {}, hook};
    expect(inplace_left.add("H", odds::BigInt{1}).ok() &&
               inplace_zero.add("Z", odds::BigInt{0}).ok(),
           "seed in-place zero-total operand");
    const auto inplace_zero_status = inplace_left.convolve_in_place(inplace_zero);
    expect(!inplace_zero_status.ok() && inplace_zero_status.error == odds::Error::zero_total,
           "zero-total operand convolve_in_place returns zero_total");
    expect(inplace_left.size() == 1 && inplace_left.find("H") != nullptr &&
               inplace_left.total() == odds::BigInt{1},
           "zero-total operand convolve_in_place leaves state");

    StringOdds missing_inplace{identity_hash};
    expect(missing_inplace.add("H", odds::BigInt{1}).ok(), "seed missing in-place hook");
    const auto missing_inplace_status = missing_inplace.convolve_in_place(missing_inplace.copy());
    expect(!missing_inplace_status.ok() &&
               missing_inplace_status.error == odds::Error::nil_convolve_in_place,
           "missing in-place hook is checked before zero_total");
}

}  // namespace

int main() {
    test_add_and_reduce();
    test_scale_zero_and_one();
    test_large_weight_and_add_odds();
    test_add_odds_rescale_and_replace();
    test_convolve_and_sample();
    test_convolve_in_place();
    test_empty_convolution();
    test_copyfn_clones_pointer_payload();
    return finish_tests("bigint_odds_test");
}
