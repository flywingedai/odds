# OddsBigInt

Use `OddsBigInt` when mass must stay exact and may grow past `uint64`. Convolution and `extend_odds` keep weights in `BigInt`. `reduce` divides every weight and `total()` by the GCD of the entry masses.

Shared `Status`, hooks, and flags are in [README.md](README.md).

```cpp
#include <odds/odds.hpp>

#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>
```

## BigInt weights

```cpp
odds::BigInt zero;
odds::BigInt one{1};
odds::BigInt wide{1};
wide *= 1ull << 63;
wide *= 4;  // 2^65

zero.is_zero();
one.is_one();

std::uint64_t narrowed = 0;
wide.to_uint64(narrowed);  // false when the value does not fit

odds::BigInt sum = one + odds::BigInt{2};
odds::BigInt product = one * 6;
sum += one;
product *= odds::BigInt{6};
std::cout << odds::bigint_string(product) << ' ' << product << '\n';
std::cout << odds::bigint_to_double(product) << '\n';
std::cout << odds::gcd_bigint(odds::BigInt{12}, odds::BigInt{18}) << '\n';
```

`BigInt` is unsigned. Comparisons, `+`, `-`, `*`, `/`, and `%` are available. Print with `operator<<` or `bigint_string`.

## Construction

```cpp
auto hash = [](const std::string& s) { return s; };
auto dist = odds::make_bigint<std::string, std::string>(hash);

odds::OddsBigInt<std::string, std::string, odds::IdentityHash> same_key{
    odds::IdentityHash{}};
```

```cpp
auto combine = [](const std::string& existing, const std::string& incoming) {
    return existing + "+" + incoming;
};
auto combine_in_place = combine;
auto convolve = [](auto*, const odds::EntryBigInt<std::string, std::string>& a,
                   const odds::EntryBigInt<std::string, std::string>& b) {
    const std::string next = a.data + b.data;
    return std::vector<odds::EntryBigInt<std::string, std::string>>{
        {next, next, odds::BigInt{1}}};
};
auto convolve_in_place = [](auto* self,
                            const odds::EntryBigInt<std::string, std::string>& a,
                            const odds::EntryBigInt<std::string, std::string>& b) {
    return self->add(a.data + b.data, odds::BigInt{1});
};
auto display = [](const std::string& s) { return s; };

using FullOdds =
    odds::OddsBigInt<std::string, std::string, decltype(hash), odds::IdentityCopy,
                     decltype(combine), decltype(combine_in_place), decltype(convolve),
                     decltype(convolve_in_place), decltype(display)>;

FullOdds full{hash, {}, combine, combine_in_place, convolve, convolve_in_place, display};
```

Custom key type with no `std::hash`:

```cpp
struct Key {
    int value = 0;
    bool operator==(const Key& other) const { return value == other.value; }
};
struct KeyHash {
    std::size_t operator()(const Key& key) const {
        return static_cast<std::size_t>(key.value);
    }
};

auto key_hash_fn = [](int data) { return Key{data}; };
odds::OddsBigInt<int, Key, decltype(key_hash_fn), odds::IdentityCopy, odds::NoHook,
                 odds::NoHook, odds::NoHook, odds::NoHook, odds::DefaultDisplay, KeyHash>
    keyed{key_hash_fn, {}, {}, {}, {}, {}, {}, KeyHash{}};
keyed.add(7, odds::BigInt{3});
```

Public hook fields:

```cpp
const std::string heads{"heads"};
dist.hash_function(heads);
dist.copy_function(heads);
dist.display_function(heads);
dist.key_hash(heads);
```

## Entries

```cpp
auto entry = odds::make_entry_bigint<std::string, std::string>("heads", "heads",
                                                              odds::BigInt{1});
auto hashed =
    odds::make_entry_bigint<std::string, std::string>(hash, "tails", odds::BigInt{1});
auto copied = odds::copy_entry_bigint(entry);
std::cout << odds::entry_bigint_string(entry) << '\n';
```

## Add and combine

```cpp
dist.add("heads", odds::BigInt{1});
dist.add("heads", odds::BigInt{1});
dist.add("zero", odds::BigInt{0});
dist.add("wide", wide);  // mass beyond uint64
dist.add_entry(hashed);

full.add_combine("heads", odds::BigInt{1});
full.add_entry_combine(entry);
full.add_combine_in_place("heads", odds::BigInt{1});
full.add_entry_combine_in_place(entry);
```

Each combine hook call receives both payloads cloned through `CopyFn`. The hook result is stored through `CopyFn`.

```cpp
auto extra = odds::make_bigint<std::string, std::string>(hash);
extra.add("edge", odds::BigInt{1});
extra.add("center", odds::BigInt{1});
dist.add_odds(extra, odds::BigInt{2});
```

`add_odds` uses the integer rescale model. Let `g = gcd(other.total(), weight)`. This distribution is scaled by `other.total() / g`, then each `other` entry is added scaled by `weight / g`. Existing weights can change. `{a:1}` plus `add_odds({x:2, y:2}, 2)` yields total `6` and `a` weight `2`.

## Copy, clear, reference

```cpp
auto snapshot = dist.copy();          // clone stored payloads through copy_function
auto implicit = dist;                 // same clone as copy()
auto empty = dist.as_reference();
dist.clear();
```

`CopyFn` clones stored payloads. Implicit copy and copy-assignment use the same hook. Combine hook calls clone both payloads through `CopyFn`. Move transfers ownership. Applying `CopyFn` again to a stored value must leave that value equivalent.

## Remove and replace

```cpp
odds::BigIntMassResult by_key = snapshot.remove_hash("heads");
snapshot.remove_data("tails");
snapshot.remove_entry(entry);

auto subset = snapshot.as_reference();
subset.add("edge", odds::BigInt{1});
snapshot.remove_subset(subset);

auto replacement = snapshot.as_reference();
replacement.add("miss", odds::BigInt{1});
replacement.add("hit", odds::BigInt{1});
snapshot.replace_subset_with_odds(subset, replacement);
snapshot.replace_hash_with_odds("center", replacement);
snapshot.replace_data_with_odds("hit", replacement);
snapshot.replace_entry_with_odds(entry, replacement);

snapshot.replace_subset_with_data(subset, "gone");
snapshot.replace_hash_with_data("miss", "crit");
snapshot.replace_entry_with_data(entry, "heads");
snapshot.replace_data_with_data("crit", "hit");
```

`replace_*_with_odds` removes the selected mass, then calls `add_odds` with that mass. Because integer `add_odds` rescales, surviving weights can change. Replacing `a` in `{a:1, b:1}` with a replacement of total mass `2` yields total `4` and `b` weight `2`.

## Scale, reduce, merge

```cpp
dist.add("a", odds::BigInt{2});
dist.add("b", odds::BigInt{4});
dist.scale(odds::BigInt{3});
dist.scale(odds::BigInt{1});  // entries unchanged
dist.reduce();
dist.reduce_parallel();
dist.reduce_parallel(2);

auto other = dist.copy();
other.add("c", odds::BigInt{1});
dist.merge(other);
full.merge_combine(full.copy());
full.merge_combine_in_place(full.copy());
```

`scale(0)` clears the distribution: no entries, `total() == 0`.

## Convolution and extend

```cpp
FullOdds left = full.copy();
left.add("H", odds::BigInt{1});
left.add("T", odds::BigInt{1});
left.convolve(left.copy());
left.convolve(left.copy(), left.copy());

FullOdds inplace{hash, {}, combine, combine_in_place, convolve, convolve_in_place,
                 display};
inplace.add("H", odds::BigInt{1});
inplace.convolve_in_place(inplace.copy());
```

`convolve` and `convolve_in_place` clone both parent entries through `CopyFn` before each hook call. `convolve_in_place` copies the current distribution, clears that working copy before each pairwise step, then calls the in-place hook once per pair. The hook writes children into the receiver, typically with `add`, and returns that write's `Status`. A failed mutation fails the call.

`convolve` and `convolve_in_place` return `empty_operands` when called with no operands, and the matching nil-hook error when the hook is missing. After those checks, an empty receiver or operand, or one with total mass 0, returns `zero_total` and leaves the distribution unchanged.

```cpp
auto labels = odds::make_bigint<std::string, std::string>(hash);
labels.add("aa", odds::BigInt{2});
labels.add("ab", odds::BigInt{2});
labels.extend([](const auto& entry) { return entry.data.substr(0, 1); });
labels.extend_parallel([](const auto& entry) { return entry.data; });

labels.extend_odds([&](const auto& parent, const auto& entry) {
    auto child = parent.as_reference();
    child.add(entry.data + "0", odds::BigInt{1});
    child.add(entry.data + "1", odds::BigInt{1});
    return child;
});
labels.extend_odds_parallel(
    [&](const auto& parent, const auto& entry) {
        auto child = parent.as_reference();
        child.add(entry.data, odds::BigInt{1});
        return child;
    },
    odds::OddsFlags::add_default, 2);
```

## Conditions

```cpp
labels.condition_weight([](const auto& e) { return e.data == "a"; });
labels.condition_all_true([](const auto& e) { return !e.data.empty(); });
labels.condition_all_false([](const auto& e) { return e.data == "missing"; });

auto parts = labels.split_by_conditions(
    [](const auto& e) { return e.data == "a"; },
    [](const auto& e) { return e.data == "b"; });

labels.remove_condition([](const auto& e) { return e.data == "drop"; });
```

## Sampling and inspection

```cpp
std::mt19937_64 rng{1};
auto drawn = labels.sample(rng);
auto any = labels.sample();

labels.first();                   // optional first payload, or nullopt if empty
labels.to_string();
labels.exists_hash("a");
labels.exists_data("a");
labels.find("a");
labels.size();
labels.total();          // const BigInt&
labels.entries();
labels.hash_weights();

auto ordered = labels.sorted_entries([](const auto& a, const auto& b) {
    return odds::sort_weight_desc_bigint(a, b) < 0;
});
labels.min_entry();
labels.max_entry();
if (const auto* hit = labels.find("a")) {
    // Scales weight by 100 in BigInt, then rounds (weight * 100) / total to `double`.
    labels.weight_as_percent(hit->weight);
}

// `bigint_ratio_as_double(numerator, denominator)` is also available for other normalizations.

std::cout << odds::sort_weight_asc_bigint(*ordered.front(), *ordered.back()) << '\n';
```

Sampling draws in proportion to exact mass, including totals that do not fit in `uint64`. Empty distributions, or total mass 0, make `sample` return `std::nullopt`.

## Rehash and translate

```cpp
labels.add_entry(odds::make_entry_bigint<std::string, std::string>("old", "new",
                                                                 odds::BigInt{4}));
labels.update_hashes();

auto as_ints = labels.translate<int, int>(
    [](const auto& entry) { return static_cast<int>(entry.data.size()); },
    [](int n) { return n; });
```

`translate` clones each source entry through `CopyFn`, then returns a hash-only distribution of the same weight type. On failure it returns an empty distribution.

## 25d6 walkthrough

`6^25` does not fit in `uint64`. The support is still only the sums `25` through `150`.

```cpp
auto face_hash = [](int face) { return face; };
auto sum_faces = [](auto*, const odds::EntryBigInt<int, int>& a,
                    const odds::EntryBigInt<int, int>& b) {
    const int next = a.data + b.data;
    return std::vector<odds::EntryBigInt<int, int>>{{next, next, odds::BigInt{1}}};
};
odds::OddsBigInt<int, int, decltype(face_hash), odds::IdentityCopy, odds::NoHook,
                 odds::NoHook, decltype(sum_faces)>
    die{face_hash, {}, {}, {}, sum_faces};
for (int face = 1; face <= 6; ++face) {
    die.add(face, odds::BigInt{1});
}

auto sums = die.copy();
for (int i = 1; i < 25; ++i) {
    sums.convolve(die);
}
```
