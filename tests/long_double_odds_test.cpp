#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cmath>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace {

auto identity_hash = [](const std::string& s) { return s; };

using StringOdds = odds::OddsLongDouble<std::string, std::string, decltype(identity_hash)>;

long double sum_weights(const StringOdds& o) {
    long double sum = 0.0L;
    for (const auto& entry : o.entries()) {
        sum += entry.weight;
    }
    return sum;
}

void test_add_and_reject() {
    StringOdds o{identity_hash};
    expect(o.add("a", 0.25L).ok(), "long double add succeeds");
    expect(o.add("a", 0.75L).ok(), "long double collision add");
    expect(o.total() == 1.0L && sum_weights(o) == 1.0L, "long double total invariant");
    expect(!o.add("b", -1.0L).ok(), "negative weight rejected");
    expect(!o.add("b", std::numeric_limits<long double>::infinity()).ok(), "inf rejected");
    expect(!o.add("b", std::numeric_limits<long double>::quiet_NaN()).ok(), "nan rejected");
}

void test_scale_zero_and_one() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2.0L).ok() && o.add("b", 3.0L).ok(), "seed long double scale");
    expect(o.scale(1.0L).ok(), "long double scale(1) succeeds");
    expect(o.size() == 2 && o.total() == 5.0L && o.find("a")->weight == 2.0L &&
               o.find("b")->weight == 3.0L,
           "long double scale(1) leaves entries unchanged");
    expect(o.scale(0.0L).ok(), "long double scale(0) succeeds");
    expect(o.size() == 0 && o.total() == 0.0L && o.entries().empty(),
           "long double scale(0) clears");
    expect(!o.sample().has_value(), "long double scale(0) sample is empty");
}

void test_normalize_and_add_odds() {
    StringOdds o{identity_hash};
    expect(o.add("a", 2.0L).ok() && o.add("b", 2.0L).ok(), "seed long double odds");
    o.reduce();
    const auto* a = o.find("a");
    const auto* b = o.find("b");
    expect(a != nullptr && b != nullptr && std::abs(a->weight - 1.0L) < 1e-15L &&
               std::abs(b->weight - 1.0L) < 1e-15L,
           "equal weights reduce to 1");
    expect(std::abs(o.total() - 2.0L) < 1e-15L, "equal-weight reduce keeps total as entry count");

    StringOdds skewed{identity_hash};
    expect(skewed.add("lo", 1.0L).ok() && skewed.add("hi", 100.0L).ok(), "seed skewed odds");
    skewed.reduce();
    const auto* lo = skewed.find("lo");
    const auto* hi = skewed.find("hi");
    expect(lo != nullptr && hi != nullptr && std::abs(lo->weight * hi->weight - 1.0L) < 1e-15L,
           "reduce sets geometric mean of extremes to 1");

    StringOdds extra{identity_hash};
    expect(extra.add("c", 1.0L).ok() && extra.add("d", 1.0L).ok(), "seed injected odds");
    expect(o.add_odds(extra, 1.0L).ok(), "add_odds injects mass");
    expect(std::abs(o.total() - 3.0L) < 1e-15L, "add_odds grows total by injected mass");
}

void test_add_odds_inject_and_replace() {
    StringOdds o{identity_hash};
    expect(o.add("a", 1.0L).ok(), "seed long double add_odds receiver");
    StringOdds extra{identity_hash};
    expect(extra.add("x", 2.0L).ok() && extra.add("y", 2.0L).ok(),
           "seed long double add_odds other");
    expect(o.add_odds(extra, 2.0L).ok(), "long double add_odds succeeds");
    expect(std::abs(o.total() - 3.0L) < 1e-15L, "long double add_odds total is 3");
    expect(o.find("a") != nullptr && std::abs(o.find("a")->weight - 1.0L) < 1e-15L,
           "long double add_odds leaves a at 1");
    expect(o.find("x") != nullptr && std::abs(o.find("x")->weight - 1.0L) < 1e-15L &&
               o.find("y") != nullptr && std::abs(o.find("y")->weight - 1.0L) < 1e-15L,
           "long double add_odds injects other scaled by weight / total");
    expect(std::abs(sum_weights(o) - o.total()) < 1e-15L,
           "long double add_odds keeps total invariant");

    StringOdds replaced{identity_hash};
    expect(replaced.add("a", 1.0L).ok() && replaced.add("b", 1.0L).ok(),
           "seed long double replace");
    StringOdds replacement{identity_hash};
    expect(replacement.add("x", 1.0L).ok() && replacement.add("y", 1.0L).ok(),
           "seed long double replacement");
    expect(replaced.replace_hash_with_odds("a", replacement).ok(),
           "long double replace succeeds");
    expect(std::abs(replaced.total() - 2.0L) < 1e-15L, "long double replace total is 2");
    expect(replaced.find("b") != nullptr && std::abs(replaced.find("b")->weight - 1.0L) < 1e-15L,
           "long double replace leaves surviving b at 1");
    expect(!replaced.exists_hash("a") && replaced.exists_hash("x") && replaced.exists_hash("y"),
           "long double replace swaps a for the replacement keys");
}

void test_convolve_and_sample() {
    auto convolve = [](auto*, const StringOdds::Entry& a, const StringOdds::Entry& b) {
        return std::vector<StringOdds::Entry>{odds::make_entry_long_double<std::string, std::string>(
            a.data + b.data, a.data + b.data, 1.0L)};
    };
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, decltype(convolve)>
        left{identity_hash, {}, {}, {}, convolve};
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, decltype(convolve)>
        right{identity_hash, {}, {}, {}, convolve};
    expect(left.add("H", 1.0L).ok() && left.add("T", 1.0L).ok(), "left coin");
    expect(right.add("H", 1.0L).ok() && right.add("T", 1.0L).ok(), "right coin");
    expect(left.convolve(right).ok(), "long double convolve");
    expect(left.size() == 4, "HH HT TH TT outcomes");
    expect(left.total() > 0.0L && std::isfinite(left.total()), "convolve then reduce");
    const auto drawn = left.sample();
    expect(drawn.has_value(), "long double sample returns an entry");
}

void test_convolve_in_place() {
    using Entry = StringOdds::Entry;
    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        return self->add(a.data + b.data, 1.0L);
    };
    using HookOdds =
        odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                             odds::NoHook, odds::NoHook, odds::NoHook, decltype(hook)>;

    HookOdds left{identity_hash, {}, {}, {}, {}, hook};
    HookOdds right{identity_hash, {}, {}, {}, {}, hook};
    expect(left.add("H", 1.0L).ok() && right.add("H", 1.0L).ok(), "seed in-place convolution");
    expect(left.convolve_in_place(right).ok(), "in-place convolution succeeds");
    expect(left.size() == 1 && left.find("HH") != nullptr && left.find("H") == nullptr,
           "original keys are gone after in-place convolution");

    HookOdds fold{identity_hash, {}, {}, {}, {}, hook};
    HookOdds first{identity_hash, {}, {}, {}, {}, hook};
    HookOdds second{identity_hash, {}, {}, {}, {}, hook};
    expect(fold.add("A", 1.0L).ok() && first.add("B", 1.0L).ok() && second.add("C", 1.0L).ok(),
           "seed left fold");
    expect(fold.convolve_in_place(first, second).ok(), "left fold of two operands");
    expect(fold.size() == 1 && fold.find("ABC") != nullptr && fold.find("AB") == nullptr,
           "left fold uses the previous convolution result");

    StringOdds missing{identity_hash};
    expect(missing.add("H", 1.0L).ok(), "seed missing hook");
    const auto missing_status = missing.convolve_in_place(missing.copy());
    expect(!missing_status.ok() && missing_status.error == odds::Error::nil_convolve_in_place,
           "missing hook returns nil_convolve_in_place");
    expect(missing.size() == 1 && missing.find("H") != nullptr, "missing hook leaves state");

    const auto empty_status = left.convolve_in_place();
    expect(!empty_status.ok() && empty_status.error == odds::Error::empty_operands,
           "empty operands returns empty_operands");

    auto fail_hook = [](auto* self, const Entry&, const Entry&) {
        return self->add("bad", -1.0L);
    };
    odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                         odds::NoHook, odds::NoHook, odds::NoHook, decltype(fail_hook)>
        failing{identity_hash, {}, {}, {}, {}, fail_hook};
    expect(failing.add("H", 1.0L).ok(), "seed failed mutation");
    auto operand = failing.as_reference();
    expect(operand.add("H", 1.0L).ok(), "seed failed mutation operand");
    const auto fail_status = failing.convolve_in_place(operand);
    expect(!fail_status.ok() && fail_status.error == odds::Error::negative_weight,
           "failed hook write fails the call");
    expect(failing.size() == 1 && failing.find("H") != nullptr && failing.total() == 1.0L,
           "failed mutation leaves original state");
}

void test_copyfn_clones_pointer_payload() {
    using Payload = std::shared_ptr<std::string>;
    using Entry = odds::EntryLongDouble<Payload, std::string>;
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

    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy)> o{hash, copy};
    expect(o.add(std::make_shared<std::string>("v"), 1.0L).ok(), "long double pointer add");
    auto copied = o;
    expect(copied.find("v") != nullptr && o.find("v") != nullptr &&
               copied.find("v")->data.get() != o.find("v")->data.get(),
           "long double implicit copy detaches pointer payload");
    *copied.find("v")->data = "changed";
    expect(*o.find("v")->data == "v", "long double mutating implicit copy leaves original");

    auto assigned = o.as_reference();
    assigned = o;
    const auto* original = o.find("v");
    const auto* assigned_entry = assigned.find("v");
    expect(assigned_entry != nullptr && assigned_entry->data && original != nullptr &&
               assigned_entry->data.get() != original->data.get(),
           "long double copy assignment detaches pointer payload");
    *assigned_entry->data = "assigned";
    expect(*original->data == "v", "long double mutating assigned copy leaves original");

    const auto kept_extend = o.find("v")->data;
    expect(o.extend(mutate_map).ok(), "long double extend with mutating mapper");
    expect(*kept_extend == "v", "long double extend mapper write leaves stored payload");

    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy)> parallel{hash, copy};
    expect(parallel.add(std::make_shared<std::string>("a"), 1.0L).ok() &&
               parallel.add(std::make_shared<std::string>("b"), 1.0L).ok(),
           "seed long double extend_parallel clone");
    const auto kept_a = parallel.find("a")->data;
    const auto kept_b = parallel.find("b")->data;
    expect(parallel.extend_parallel(mutate_map, 2).ok(),
           "long double extend_parallel mutating mapper");
    expect(*kept_a == "a" && *kept_b == "b",
           "long double extend_parallel mapper write leaves stored payload");

    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return self->add(std::make_shared<std::string>("C"), 1.0L);
    };
    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                         odds::NoHook, odds::NoHook, decltype(hook)>
        left{hash, copy, {}, {}, {}, hook};
    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                         odds::NoHook, odds::NoHook, decltype(hook)>
        right{hash, copy, {}, {}, {}, hook};
    expect(left.add(std::make_shared<std::string>("L"), 1.0L).ok() &&
               right.add(std::make_shared<std::string>("R"), 1.0L).ok(),
           "seed long double convolve_in_place clone");
    const auto kept_left = left.find("L")->data;
    const auto kept_right = right.find("R")->data;
    clones = 0;
    expect(left.convolve_in_place(right).ok(), "long double convolve_in_place mutating hook");
    expect(*kept_left == "L",
           "long double convolve_in_place snapshot write leaves original payload");
    expect(*kept_right == "R",
           "long double convolve_in_place hook write leaves operand payload");
    expect(clones >= 3, "long double convolve_in_place snapshot clones through CopyFn");

    auto convolve = [](auto*, const Entry& a, const Entry& b) {
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return std::vector<Entry>{odds::make_entry_long_double<Payload, std::string>(
            std::string("C"), std::make_shared<std::string>("C"), 1.0L)};
    };
    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                         odds::NoHook, decltype(convolve)>
        alloc_left{hash, copy, {}, {}, convolve};
    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                         odds::NoHook, decltype(convolve)>
        alloc_right{hash, copy, {}, {}, convolve};
    expect(alloc_left.add(std::make_shared<std::string>("L"), 1.0L).ok() &&
               alloc_right.add(std::make_shared<std::string>("R"), 1.0L).ok(),
           "seed long double convolve clone");
    const auto kept_alloc_left = alloc_left.find("L")->data;
    const auto kept_alloc_right = alloc_right.find("R")->data;
    expect(alloc_left.convolve(alloc_right).ok(), "long double convolve mutating hook");
    expect(*kept_alloc_left == "L", "long double convolve hook write leaves receiver payload");
    expect(*kept_alloc_right == "R", "long double convolve hook write leaves operand payload");

    std::vector<std::string> seen_inplace;
    auto pair_hook = [&seen_inplace](auto* self, const Entry& a, const Entry& b) {
        seen_inplace.push_back(*a.data + *b.data);
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return self->add(std::make_shared<std::string>("C"), 1.0L);
    };
    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                         odds::NoHook, odds::NoHook, decltype(pair_hook)>
        pair_left{hash, copy, {}, {}, {}, pair_hook};
    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                         odds::NoHook, odds::NoHook, decltype(pair_hook)>
        pair_right{hash, copy, {}, {}, {}, pair_hook};
    expect(pair_left.add(std::make_shared<std::string>("L"), 1.0L).ok() &&
               pair_right.add(std::make_shared<std::string>("R1"), 1.0L).ok() &&
               pair_right.add(std::make_shared<std::string>("R2"), 1.0L).ok(),
           "seed long double convolve_in_place later-pair clone");
    expect(pair_left.convolve_in_place(pair_right).ok(),
           "long double convolve_in_place later-pair mutating hook");
    expect(seen_inplace.size() == 2 &&
               ((seen_inplace[0] == "LR1" && seen_inplace[1] == "LR2") ||
                (seen_inplace[0] == "LR2" && seen_inplace[1] == "LR1")),
           "long double convolve_in_place hook write leaves later pair payloads");

    std::vector<std::string> seen_alloc;
    auto pair_convolve = [&seen_alloc](auto*, const Entry& a, const Entry& b) {
        seen_alloc.push_back(*a.data + *b.data);
        *a.data = "left-mutated";
        *b.data = "mutated-right";
        return std::vector<Entry>{odds::make_entry_long_double<Payload, std::string>(
            std::string("C"), std::make_shared<std::string>("C"), 1.0L)};
    };
    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                         odds::NoHook, decltype(pair_convolve)>
        pair_alloc_left{hash, copy, {}, {}, pair_convolve};
    odds::OddsLongDouble<Payload, std::string, decltype(hash), decltype(copy), odds::NoHook,
                         odds::NoHook, decltype(pair_convolve)>
        pair_alloc_right{hash, copy, {}, {}, pair_convolve};
    expect(pair_alloc_left.add(std::make_shared<std::string>("L"), 1.0L).ok() &&
               pair_alloc_right.add(std::make_shared<std::string>("R1"), 1.0L).ok() &&
               pair_alloc_right.add(std::make_shared<std::string>("R2"), 1.0L).ok(),
           "seed long double convolve later-pair clone");
    expect(pair_alloc_left.convolve(pair_alloc_right).ok(),
           "long double convolve later-pair mutating hook");
    expect(seen_alloc.size() == 2 &&
               ((seen_alloc[0] == "LR1" && seen_alloc[1] == "LR2") ||
                (seen_alloc[0] == "LR2" && seen_alloc[1] == "LR1")),
           "long double convolve hook write leaves later pair payloads");
}

void test_empty_convolution() {
    using Entry = StringOdds::Entry;
    auto convolve = [](auto*, const Entry& a, const Entry& b) {
        return std::vector<Entry>{odds::make_entry_long_double<std::string, std::string>(
            a.data + b.data, a.data + b.data, 1.0L)};
    };
    using AllocOdds =
        odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                             odds::NoHook, odds::NoHook, decltype(convolve)>;
    auto hook = [](auto* self, const Entry& a, const Entry& b) {
        return self->add(a.data + b.data, 1.0L);
    };
    using HookOdds =
        odds::OddsLongDouble<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                             odds::NoHook, odds::NoHook, odds::NoHook, decltype(hook)>;

    AllocOdds empty_left{identity_hash, {}, {}, {}, convolve};
    AllocOdds right{identity_hash, {}, {}, {}, convolve};
    expect(right.add("T", 1.0L).ok(), "seed empty-left operand");
    const auto empty_left_status = empty_left.convolve(right);
    expect(!empty_left_status.ok() && empty_left_status.error == odds::Error::zero_total,
           "empty left convolve returns zero_total");
    expect(empty_left.size() == 0 && empty_left.total() == 0.0L, "empty left convolve leaves state");

    AllocOdds left{identity_hash, {}, {}, {}, convolve};
    AllocOdds empty_right{identity_hash, {}, {}, {}, convolve};
    expect(left.add("H", 1.0L).ok(), "seed empty-right receiver");
    const auto empty_right_status = left.convolve(empty_right);
    expect(!empty_right_status.ok() && empty_right_status.error == odds::Error::zero_total,
           "empty operand convolve returns zero_total");
    expect(left.size() == 1 && left.find("H") != nullptr && left.total() == 1.0L,
           "empty operand convolve leaves state");

    AllocOdds zero_left{identity_hash, {}, {}, {}, convolve};
    expect(zero_left.add("Z", 0.0L).ok(), "seed zero-total receiver");
    const auto zero_left_status = zero_left.convolve(right);
    expect(!zero_left_status.ok() && zero_left_status.error == odds::Error::zero_total,
           "zero-total receiver convolve returns zero_total");
    expect(zero_left.size() == 1 && zero_left.total() == 0.0L, "zero-total receiver leaves state");

    AllocOdds zero_right{identity_hash, {}, {}, {}, convolve};
    expect(zero_right.add("Z", 0.0L).ok(), "seed zero-total operand");
    const auto zero_right_status = left.convolve(zero_right);
    expect(!zero_right_status.ok() && zero_right_status.error == odds::Error::zero_total,
           "zero-total operand convolve returns zero_total");
    expect(left.size() == 1 && left.find("H") != nullptr && left.total() == 1.0L,
           "zero-total operand leaves state");

    AllocOdds fold = left.copy();
    const auto fold_status = fold.convolve(right, empty_right);
    expect(!fold_status.ok() && fold_status.error == odds::Error::zero_total,
           "left fold with empty operand returns zero_total");
    expect(fold.size() == 1 && fold.find("H") != nullptr && fold.total() == 1.0L,
           "left fold empty operand leaves state");

    const auto no_operands = left.convolve();
    expect(!no_operands.ok() && no_operands.error == odds::Error::empty_operands,
           "convolve with no operands returns empty_operands");

    StringOdds missing{identity_hash};
    StringOdds missing_right{identity_hash};
    expect(missing_right.add("T", 1.0L).ok(), "seed missing-hook operand");
    const auto missing_empty = missing.convolve(missing_right);
    expect(!missing_empty.ok() && missing_empty.error == odds::Error::nil_convolve_function,
           "missing hook is checked before zero_total");
    const auto missing_none = missing.convolve();
    expect(!missing_none.ok() && missing_none.error == odds::Error::empty_operands,
           "empty operands is checked before missing hook");

    HookOdds inplace_empty{identity_hash, {}, {}, {}, {}, hook};
    HookOdds inplace_right{identity_hash, {}, {}, {}, {}, hook};
    expect(inplace_right.add("T", 1.0L).ok(), "seed in-place empty-left operand");
    const auto inplace_empty_status = inplace_empty.convolve_in_place(inplace_right);
    expect(!inplace_empty_status.ok() && inplace_empty_status.error == odds::Error::zero_total,
           "empty left convolve_in_place returns zero_total");
    expect(inplace_empty.size() == 0 && inplace_empty.total() == 0.0L,
           "empty left convolve_in_place leaves state");

    HookOdds inplace_left{identity_hash, {}, {}, {}, {}, hook};
    HookOdds inplace_zero{identity_hash, {}, {}, {}, {}, hook};
    expect(inplace_left.add("H", 1.0L).ok() && inplace_zero.add("Z", 0.0L).ok(),
           "seed in-place zero-total operand");
    const auto inplace_zero_status = inplace_left.convolve_in_place(inplace_zero);
    expect(!inplace_zero_status.ok() && inplace_zero_status.error == odds::Error::zero_total,
           "zero-total operand convolve_in_place returns zero_total");
    expect(inplace_left.size() == 1 && inplace_left.find("H") != nullptr &&
               inplace_left.total() == 1.0L,
           "zero-total operand convolve_in_place leaves state");

    StringOdds missing_inplace{identity_hash};
    expect(missing_inplace.add("H", 1.0L).ok(), "seed missing in-place hook");
    const auto missing_inplace_status = missing_inplace.convolve_in_place(missing_inplace.copy());
    expect(!missing_inplace_status.ok() &&
               missing_inplace_status.error == odds::Error::nil_convolve_in_place,
           "missing in-place hook is checked before zero_total");
}

}  // namespace

int main() {
    test_add_and_reject();
    test_scale_zero_and_one();
    test_normalize_and_add_odds();
    test_add_odds_inject_and_replace();
    test_convolve_and_sample();
    test_convolve_in_place();
    test_empty_convolution();
    test_copyfn_clones_pointer_payload();
    return finish_tests("long_double_odds_test");
}
