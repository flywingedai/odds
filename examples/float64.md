# OddsFloat64

Use `OddsFloat64` when mass is approximate: probabilities, rates, or any non-integer weight. `add` refuses NaN, Inf, and negative values. `reduce` scales so the geometric mean of the smallest and largest positive weights is `1`.

Shared `Status`, hooks, and flags are in [README.md](README.md).

```cpp
#include <odds/odds.hpp>

#include <iostream>
#include <limits>
#include <random>
#include <string>
#include <vector>
```

## Construction

```cpp
auto hash = [](const std::string& s) { return s; };
auto dist = odds::make_float64<std::string, std::string>(hash);

odds::OddsFloat64<std::string, std::string, odds::IdentityHash> same_key{
    odds::IdentityHash{}};
```

```cpp
auto combine = [](const std::string& existing, const std::string& incoming) {
    return existing + "+" + incoming;
};
auto combine_in_place = combine;
auto convolve = [](auto*, const odds::EntryFloat64<std::string, std::string>& a,
                   const odds::EntryFloat64<std::string, std::string>& b) {
    const std::string next = a.data + "+" + b.data;
    return std::vector<odds::EntryFloat64<std::string, std::string>>{{next, next, 1.0}};
};
auto convolve_in_place = [](auto* self,
                            const odds::EntryFloat64<std::string, std::string>& a,
                            const odds::EntryFloat64<std::string, std::string>& b) {
    return self->add(a.data + "+" + b.data, 1.0);
};
auto display = [](const std::string& s) { return s; };

using FullOdds =
    odds::OddsFloat64<std::string, std::string, decltype(hash), odds::IdentityCopy,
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
odds::OddsFloat64<int, Key, decltype(key_hash_fn), odds::IdentityCopy, odds::NoHook,
                  odds::NoHook, odds::NoHook, odds::NoHook, odds::DefaultDisplay, KeyHash>
    keyed{key_hash_fn, {}, {}, {}, {}, {}, {}, KeyHash{}};
keyed.add(7, 0.5);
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
auto entry = odds::make_entry_float64<std::string, std::string>("heads", "heads", 0.5);
auto hashed = odds::make_entry_float64<std::string, std::string>(hash, "tails", 0.5);
auto copied = odds::copy_entry_float64(entry);
std::cout << odds::entry_float64_string(entry) << '\n';
```

`make_entry_float64` does not validate weight. `add` and `add_entry` refuse NaN, Inf, and negative mass.

## Add and combine

```cpp
dist.add("heads", 0.5);
dist.add("heads", 0.5);        // collision sums weight, keeps existing payload
dist.add("zero", 0.0);
dist.add_entry(hashed);

full.add_combine("heads", 0.5);
full.add_entry_combine(entry);
full.add_combine_in_place("heads", 0.5);
full.add_entry_combine_in_place(entry);
```

Each combine hook call receives both payloads cloned through `CopyFn`. The hook result is stored through `CopyFn`.

```cpp
auto extra = odds::make_float64<std::string, std::string>(hash);
extra.add("edge", 0.25);
extra.add("center", 0.75);
dist.add_odds(extra, 1.0);
```

`add_odds` uses the float inject model. `other` is scaled by `weight / other.total()` and added onto the existing mass. This distribution is not rescaled. `{a:1}` plus `add_odds({x:2, y:2}, 2)` yields total `3` and leaves `a` at `1`.

Refused weights leave the distribution unchanged:

```cpp
dist.add("bad", std::numeric_limits<double>::quiet_NaN());  // non_finite_float
dist.add("bad", std::numeric_limits<double>::infinity());   // non_finite_float
dist.add("bad", -0.1);                                      // negative_weight
```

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
odds::FloatMassResult by_key = snapshot.remove_hash("heads");
snapshot.remove_data("tails");
snapshot.remove_entry(entry);

auto subset = snapshot.as_reference();
subset.add("edge", 1.0);
snapshot.remove_subset(subset);

auto replacement = snapshot.as_reference();
replacement.add("miss", 0.1);
replacement.add("hit", 0.9);
snapshot.replace_subset_with_odds(subset, replacement);
snapshot.replace_hash_with_odds("center", replacement);
snapshot.replace_data_with_odds("hit", replacement);
snapshot.replace_entry_with_odds(entry, replacement);

snapshot.replace_subset_with_data(subset, "gone");
snapshot.replace_hash_with_data("miss", "crit");
snapshot.replace_entry_with_data(entry, "heads");
snapshot.replace_data_with_data("crit", "hit");
```

`replace_*_with_odds` removes the selected mass, then injects `replacement` at that mass. Surviving weights stay unchanged. Replacing `a` in `{a:1, b:1}` yields total `2` and leaves `b` at `1`.

## Scale, reduce, merge

```cpp
dist.add("a", 0.2);
dist.add("b", 0.8);
dist.scale(2.0);
dist.scale(1.0);          // entries unchanged
dist.reduce();            // geometric mean of min and max positive weights becomes 1
dist.reduce_parallel();
dist.reduce_parallel(2);

auto other = dist.copy();
other.add("c", 0.1);
dist.merge(other);
full.merge_combine(full.copy());
full.merge_combine_in_place(full.copy());
```

`scale(0)` clears the distribution: no entries, `total() == 0`.

`reduce` returns `Self&`. If scaled weights would be non-finite, it leaves the distribution unchanged. `reduce_parallel` falls back to sequential `reduce` if a worker fails.

## Convolution and extend

```cpp
FullOdds weather{hash, {}, combine, combine_in_place, convolve, convolve_in_place,
                 display};
weather.add("clear", 0.55);
weather.add("rain", 0.45);
FullOdds hit = weather.as_reference();
hit.convolve_function = convolve;
hit.add("miss", 0.05);
hit.add("hit", 0.95);
weather.convolve(hit);
weather.convolve(hit, hit);

FullOdds inplace{hash, {}, combine, combine_in_place, convolve, convolve_in_place,
                 display};
inplace.add("clear", 1.0);
inplace.convolve_in_place(inplace.copy());
```

`convolve` and `convolve_in_place` clone both parent entries through `CopyFn` before each hook call. `convolve_in_place` copies the current distribution, clears that working copy before each pairwise step, then calls the in-place hook once per pair. The hook writes children into the receiver, typically with `add`, and returns that write's `Status`. A failed mutation fails the call.

`convolve` and `convolve_in_place` return `empty_operands` when called with no operands, and the matching nil-hook error when the hook is missing. After those checks, an empty receiver or operand, or one with total mass 0, returns `zero_total` and leaves the distribution unchanged.

A pair scales when the child weight sum is greater than `1 + 1e-12`.

```cpp
auto labels = odds::make_float64<std::string, std::string>(hash);
labels.add("aa", 0.4);
labels.add("ab", 0.6);
labels.extend([](const auto& entry) { return entry.data.substr(0, 1); });
labels.extend_parallel([](const auto& entry) { return entry.data; });

labels.extend_odds([&](const auto& parent, const auto& entry) {
    auto child = parent.as_reference();
    child.add(entry.data + "0", 0.5);
    child.add(entry.data + "1", 0.5);
    return child;
});
labels.extend_odds_parallel(
    [&](const auto& parent, const auto& entry) {
        auto child = parent.as_reference();
        child.add(entry.data, 1.0);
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
labels.total();
labels.entries();
labels.hash_weights();

auto ordered = labels.sorted_entries([](const auto& a, const auto& b) {
    return odds::sort_weight_desc_float64(a, b) < 0;
});
labels.min_entry();
labels.max_entry();
if (const auto* hit_entry = labels.find("a")) {
    labels.weight_as_percent(hit_entry->weight);
}

std::cout << odds::sort_weight_asc_float64(*ordered.front(), *ordered.back()) << '\n';
```

`sample` returns `std::nullopt` when the distribution is empty or `total()` is not positive and finite.

## Rehash and translate

```cpp
labels.add_entry(
    odds::make_entry_float64<std::string, std::string>("old", "new", 0.4));
labels.update_hashes();

auto as_ints = labels.translate<int, int>(
    [](const auto& entry) { return static_cast<int>(entry.data.size()); },
    [](int n) { return n; });
```

`translate` clones each source entry through `CopyFn`, then returns a hash-only distribution of the same weight type. On failure it returns an empty distribution.

## Joint-outcome walkthrough

```cpp
auto join = [](auto*, const odds::EntryFloat64<std::string, std::string>& a,
               const odds::EntryFloat64<std::string, std::string>& b) {
    const std::string next = a.data + "+" + b.data;
    return std::vector<odds::EntryFloat64<std::string, std::string>>{{next, next, 1.0}};
};
odds::OddsFloat64<std::string, std::string, decltype(hash), odds::IdentityCopy,
                  odds::NoHook, odds::NoHook, decltype(join)>
    weather_only{hash, {}, {}, {}, join};
weather_only.add("clear", 0.55);
weather_only.add("rain", 0.30);
weather_only.add("sand", 0.15);

auto hit_only = weather_only.as_reference();
hit_only.add("miss", 0.05);
hit_only.add("hit", 0.85);
hit_only.add("crit", 0.10);
weather_only.convolve(hit_only);
weather_only.reduce();
```
