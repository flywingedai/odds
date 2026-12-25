# OddsLongDouble

Use `OddsLongDouble` when mass is approximate and `float64` does not keep enough precision. Refusal rules match `OddsFloat64`: NaN, Inf, and negative weights are rejected. `reduce` scales so the geometric mean of the smallest and largest positive weights is `1`. Convolution scales a pair when the child weight sum is greater than `1 + 1e-15`.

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
auto dist = odds::make_long_double<std::string, std::string>(hash);

odds::OddsLongDouble<std::string, std::string, odds::IdentityHash> same_key{
    odds::IdentityHash{}};
```

```cpp
auto combine = [](const std::string& existing, const std::string& incoming) {
    return existing + "+" + incoming;
};
auto combine_in_place = combine;
auto convolve = [](auto*, const odds::EntryLongDouble<std::string, std::string>& a,
                   const odds::EntryLongDouble<std::string, std::string>& b) {
    const std::string next = a.data + "+" + b.data;
    return std::vector<odds::EntryLongDouble<std::string, std::string>>{
        {next, next, 1.0L}};
};
auto convolve_in_place = [](auto* self,
                            const odds::EntryLongDouble<std::string, std::string>& a,
                            const odds::EntryLongDouble<std::string, std::string>& b) {
    return self->add(a.data + "+" + b.data, 1.0L);
};
auto display = [](const std::string& s) { return s; };

using FullOdds =
    odds::OddsLongDouble<std::string, std::string, decltype(hash), odds::IdentityCopy,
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
odds::OddsLongDouble<int, Key, decltype(key_hash_fn), odds::IdentityCopy, odds::NoHook,
                     odds::NoHook, odds::NoHook, odds::NoHook, odds::DefaultDisplay,
                     KeyHash>
    keyed{key_hash_fn, {}, {}, {}, {}, {}, {}, KeyHash{}};
keyed.add(7, 0.5L);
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
auto entry =
    odds::make_entry_long_double<std::string, std::string>("heads", "heads", 0.5L);
auto hashed = odds::make_entry_long_double<std::string, std::string>(hash, "tails", 0.5L);
auto copied = odds::copy_entry_long_double(entry);
std::cout << odds::entry_long_double_string(entry) << '\n';
```

`make_entry_long_double` does not validate weight. `add` and `add_entry` refuse NaN, Inf, and negative mass.

## Add and combine

```cpp
dist.add("heads", 0.5L);
dist.add("heads", 0.5L);
dist.add("zero", 0.0L);
dist.add_entry(hashed);

full.add_combine("heads", 0.5L);
full.add_entry_combine(entry);
full.add_combine_in_place("heads", 0.5L);
full.add_entry_combine_in_place(entry);
```

Each combine hook call receives both payloads cloned through `CopyFn`. The hook result is stored through `CopyFn`.

```cpp
auto extra = odds::make_long_double<std::string, std::string>(hash);
extra.add("edge", 0.25L);
extra.add("center", 0.75L);
dist.add_odds(extra, 1.0L);
```

`add_odds` uses the float inject model. `other` is scaled by `weight / other.total()` and added onto the existing mass. This distribution is not rescaled. `{a:1}` plus `add_odds({x:2, y:2}, 2)` yields total `3` and leaves `a` at `1`.

```cpp
dist.add("bad", std::numeric_limits<long double>::quiet_NaN());
dist.add("bad", std::numeric_limits<long double>::infinity());
dist.add("bad", -0.1L);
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
odds::LongDoubleMassResult by_key = snapshot.remove_hash("heads");
snapshot.remove_data("tails");
snapshot.remove_entry(entry);

auto subset = snapshot.as_reference();
subset.add("edge", 1.0L);
snapshot.remove_subset(subset);

auto replacement = snapshot.as_reference();
replacement.add("miss", 0.1L);
replacement.add("hit", 0.9L);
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
dist.add("a", 0.2L);
dist.add("b", 0.8L);
dist.scale(2.0L);
dist.scale(1.0L);         // entries unchanged
dist.reduce();
dist.reduce_parallel();
dist.reduce_parallel(2);

auto other = dist.copy();
other.add("c", 0.1L);
dist.merge(other);
full.merge_combine(full.copy());
full.merge_combine_in_place(full.copy());
```

`scale(0)` clears the distribution: no entries, `total() == 0`.

`reduce` returns `Self&`. If scaled weights would be non-finite, it leaves the distribution unchanged. `reduce_parallel` falls back to sequential `reduce` if a worker fails.

## Convolution and extend

```cpp
FullOdds left = full.copy();
left.add("H", 0.5L);
left.add("T", 0.5L);
left.convolve(left.copy());
left.convolve(left.copy(), left.copy());

FullOdds inplace{hash, {}, combine, combine_in_place, convolve, convolve_in_place,
                 display};
inplace.add("H", 1.0L);
inplace.convolve_in_place(inplace.copy());
```

`convolve` and `convolve_in_place` clone both parent entries through `CopyFn` before each hook call. `convolve_in_place` copies the current distribution, clears that working copy before each pairwise step, then calls the in-place hook once per pair. The hook writes children into the receiver, typically with `add`, and returns that write's `Status`. A failed mutation fails the call.

`convolve` and `convolve_in_place` return `empty_operands` when called with no operands, and the matching nil-hook error when the hook is missing. After those checks, an empty receiver or operand, or one with total mass 0, returns `zero_total` and leaves the distribution unchanged.

```cpp
auto labels = odds::make_long_double<std::string, std::string>(hash);
labels.add("aa", 0.4L);
labels.add("ab", 0.6L);
labels.extend([](const auto& entry) { return entry.data.substr(0, 1); });
labels.extend_parallel([](const auto& entry) { return entry.data; });

labels.extend_odds([&](const auto& parent, const auto& entry) {
    auto child = parent.as_reference();
    child.add(entry.data + "0", 0.5L);
    child.add(entry.data + "1", 0.5L);
    return child;
});
labels.extend_odds_parallel(
    [&](const auto& parent, const auto& entry) {
        auto child = parent.as_reference();
        child.add(entry.data, 1.0L);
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
    return odds::sort_weight_desc_long_double(a, b) < 0;
});
labels.min_entry();
labels.max_entry();
if (const auto* hit = labels.find("a")) {
    labels.weight_as_percent(hit->weight);
}

std::cout.precision(std::numeric_limits<long double>::digits10);
std::cout << odds::sort_weight_asc_long_double(*ordered.front(), *ordered.back())
          << '\n';
```

`sample` returns `std::nullopt` when the distribution is empty or `total()` is not positive and finite.

## Rehash and translate

```cpp
labels.add_entry(
    odds::make_entry_long_double<std::string, std::string>("old", "new", 0.4L));
labels.update_hashes();

auto as_ints = labels.translate<int, int>(
    [](const auto& entry) { return static_cast<int>(entry.data.size()); },
    [](int n) { return n; });
```

`translate` clones each source entry through `CopyFn`, then returns a hash-only distribution of the same weight type. On failure it returns an empty distribution.

## Repeated-trial walkthrough

Track successes across many independent trials. Child weight is `1.0L`; parent weights already carry the trial probabilities.

```cpp
auto count_hash = [](int count) { return count; };
auto add_trial = [](auto*, const odds::EntryLongDouble<int, int>& so_far,
                    const odds::EntryLongDouble<int, int>& trial) {
    const int next = so_far.data + trial.data;
    return std::vector<odds::EntryLongDouble<int, int>>{{next, next, 1.0L}};
};
odds::OddsLongDouble<int, int, decltype(count_hash), odds::IdentityCopy, odds::NoHook,
                     odds::NoHook, decltype(add_trial)>
    trial{count_hash, {}, {}, {}, add_trial};
trial.add(0, 0.3L);
trial.add(1, 0.7L);

auto dist_counts = trial.as_reference();
dist_counts.add(0, 1.0L);
for (int i = 0; i < 80; ++i) {
    dist_counts.convolve(trial);
}
dist_counts.reduce();
```
