# OddsUint64

Use `OddsUint64` when every mass is an exact non-negative integer that fits in `uint64`. Overflow is refused. A failed mutation leaves the distribution unchanged.

Shared `Status`, hooks, and flags are in [README.md](README.md).

```cpp
#include <odds/odds.hpp>

#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>
```

## Construction

`make_uint64` builds a hash-only distribution. Extra hooks need the full constructor.

```cpp
auto hash = [](const std::string& s) { return s; };
auto dist = odds::make_uint64<std::string, std::string>(hash);

odds::OddsUint64<std::string, std::string, odds::IdentityHash> same_key{
    odds::IdentityHash{}};
```

```cpp
auto combine = [](const std::string& existing, const std::string& incoming) {
    return existing + "+" + incoming;
};
auto combine_in_place = combine;
auto convolve = [](auto*, const odds::EntryUint64<std::string, std::string>& a,
                   const odds::EntryUint64<std::string, std::string>& b) {
    const std::string next = a.data + b.data;
    return std::vector<odds::EntryUint64<std::string, std::string>>{{next, next, 1}};
};
auto convolve_in_place = [](auto* self,
                            const odds::EntryUint64<std::string, std::string>& a,
                            const odds::EntryUint64<std::string, std::string>& b) {
    return self->add(a.data + b.data, 1);
};
auto display = [](const std::string& s) { return s; };

using FullOdds =
    odds::OddsUint64<std::string, std::string, decltype(hash), odds::IdentityCopy,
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
odds::OddsUint64<int, Key, decltype(key_hash_fn), odds::IdentityCopy, odds::NoHook,
                 odds::NoHook, odds::NoHook, odds::NoHook, odds::DefaultDisplay, KeyHash>
    keyed{key_hash_fn, {}, {}, {}, {}, {}, {}, KeyHash{}};
keyed.add(7, 3);
```

Public hook fields:

```cpp
const std::string heads{"heads"};
dist.hash_function(heads);
dist.copy_function(heads);
dist.display_function(heads);
dist.key_hash(heads);
// combine_function, combine_in_place, convolve_function, convolve_in_place_hook
```

## Entries

```cpp
auto entry = odds::make_entry_uint64<std::string, std::string>("heads", "heads", 1);
auto hashed = odds::make_entry_uint64<std::string, std::string>(hash, "tails", 1);
auto copied = odds::copy_entry_uint64(entry);
std::cout << odds::entry_uint64_string(entry) << '\n';
```

`make_entry_uint64` does not insert. Use `add_entry` for that.

## Add and combine

```cpp
dist.add("heads", 1);
dist.add("heads", 1);          // collision sums weight, keeps existing payload
dist.add("zero", 0);           // weight 0 is stored
dist.add_entry(hashed);

full.add_combine("heads", 1);  // collision merges payloads with combine_function
full.add_entry_combine(entry);
full.add_combine_in_place("heads", 1);
full.add_entry_combine_in_place(entry);
```

Each combine hook call receives both payloads cloned through `CopyFn`. The hook result is stored through `CopyFn`.

`add_odds` uses the integer rescale model. Let `g = gcd(other.total(), weight)`. This distribution is scaled by `other.total() / g`, then each `other` entry is added scaled by `weight / g`. Existing weights can change. `{a:1}` plus `add_odds({x:2, y:2}, 2)` yields total `6` and `a` weight `2`.

```cpp
auto extra = odds::make_uint64<std::string, std::string>(hash);
extra.add("edge", 1);
extra.add("center", 1);
dist.add_odds(extra, 2);
```

Overflow is refused:

```cpp
odds::Status overflow = dist.add("heads", ~std::uint64_t{0});
if (!overflow) {
    std::cerr << odds::error_string(overflow.error) << '\n';  // uint64_overflow
}
```

## Copy, clear, reference

```cpp
auto snapshot = dist.copy();          // clone stored payloads through copy_function
auto implicit = dist;                 // same clone as copy()
auto empty = dist.as_reference();     // same hooks, no entries
dist.clear();                         // drop entries, keep hooks
```

`CopyFn` clones stored payloads. Implicit copy and copy-assignment use the same hook. Combine hook calls clone both payloads through `CopyFn`. Move transfers ownership. Applying `CopyFn` again to a stored value must leave that value equivalent.

## Remove and replace

```cpp
odds::MassResult by_key = snapshot.remove_hash("heads");
snapshot.remove_data("tails");
snapshot.remove_entry(entry);

auto subset = snapshot.as_reference();
subset.add("edge", 1);
snapshot.remove_subset(subset);

auto replacement = snapshot.as_reference();
replacement.add("miss", 1);
replacement.add("hit", 1);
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

Replace methods fail with `zero_weight` when the removed mass is 0. Missing `remove_hash` keys return mass 0.

## Scale, reduce, merge

```cpp
dist.add("a", 2);
dist.add("b", 4);
dist.scale(3);            // every weight and total() *= 3
dist.scale(1);            // entries unchanged
dist.reduce();            // divide by GCD of entry masses
dist.reduce_parallel();   // workers == 0 uses hardware concurrency
dist.reduce_parallel(2);

auto other = dist.copy();
other.add("c", 1);
dist.merge(other);                 // collision keeps existing payload
full.merge_combine(full.copy());
full.merge_combine_in_place(full.copy());
```

`scale(0)` clears the distribution: no entries, `total() == 0`.

## Convolution and extend

Convolution multiplies each child weight by the two parent weights. Return child weight `1` for a simple pair.

```cpp
FullOdds left = full.copy();
left.add("H", 1);
left.add("T", 1);
FullOdds right = left.copy();
left.convolve(right);          // allocating path through convolve_function
left.convolve(right, right);   // left fold

FullOdds inplace{hash, {}, combine, combine_in_place, convolve, convolve_in_place,
                 display};
inplace.add("H", 1);
inplace.convolve_in_place(inplace.copy());
```

`convolve` and `convolve_in_place` clone both parent entries through `CopyFn` before each hook call. `convolve_in_place` copies the current distribution, clears that working copy before each pairwise step, then calls the in-place hook once per pair. The hook writes children into the receiver, typically with `add`, and returns that write's `Status`. A failed mutation fails the call.

`convolve` and `convolve_in_place` return `empty_operands` when called with no operands, and the matching nil-hook error when the hook is missing. After those checks, an empty receiver or operand, or one with total mass 0, returns `zero_total` and leaves the distribution unchanged.

```cpp
auto labels = odds::make_uint64<std::string, std::string>(hash);
labels.add("aa", 2);
labels.add("ab", 2);
labels.extend([](const auto& entry) { return entry.data.substr(0, 1); });
labels.extend_parallel([](const auto& entry) { return entry.data; });

labels.extend_odds([&](const auto& parent, const auto& entry) {
    auto child = parent.as_reference();
    child.add(entry.data + "0", 1);
    child.add(entry.data + "1", 1);
    return child;
});
labels.extend_odds_parallel(
    [&](const auto& parent, const auto& entry) {
        auto child = parent.as_reference();
        child.add(entry.data, 1);
        return child;
    },
    odds::OddsFlags::add_default, 2);
```

`extend` maps each payload, rehashes, and sums collisions. `extend_odds` replaces each entry with a child distribution and merges scaled children.

## Conditions

```cpp
labels.condition_weight([](const auto& e) { return e.data == "a"; });
labels.condition_all_true([](const auto& e) { return !e.data.empty(); });
labels.condition_all_false([](const auto& e) { return e.data == "missing"; });

auto parts = labels.split_by_conditions(
    [](const auto& e) { return e.data == "a"; },
    [](const auto& e) { return e.data == "b"; });
// unmatched entries go in the last distribution

labels.remove_condition([](const auto& e) { return e.data == "drop"; });
```

Empty distributions make `condition_all_true` and `condition_all_false` return true.

## Sampling and inspection

```cpp
std::mt19937_64 rng{1};
auto drawn = labels.sample(rng);  // reproducible
auto any = labels.sample();       // thread-local mt19937_64, not cryptographic

labels.first();                   // optional first payload, or nullopt if empty; not a draw
labels.to_string();
labels.exists_hash("a");
labels.exists_data("a");
labels.find("a");                 // const Entry* or nullptr
labels.size();
labels.total();
labels.entries();                 // dense storage order
labels.hash_weights();            // (hash, weight) pairs in storage order

for (const auto& entry : labels.entries()) {
    std::cout << entry.data << ' ' << entry.weight << '\n';
}

auto ordered = labels.sorted_entries([](const auto& a, const auto& b) {
    return odds::sort_weight_desc_uint64(a, b) < 0;
});
labels.min_entry();
labels.max_entry();
if (const auto* hit = labels.find("a")) {
    labels.weight_as_percent(hit->weight);
}

std::cout << odds::sort_weight_asc_uint64(*ordered.front(), *ordered.back()) << '\n';
```

Empty distributions, or total mass 0, make `sample` return `std::nullopt`.

## Rehash and translate

```cpp
labels.add_entry(odds::make_entry_uint64<std::string, std::string>("old", "new", 4));
labels.update_hashes();  // recompute keys from payload and merge collisions

auto as_ints = labels.translate<int, int>(
    [](const auto& entry) { return static_cast<int>(entry.data.size()); },
    [](int n) { return n; });
```

`translate` clones each source entry through `CopyFn`, then returns a hash-only distribution of the same weight type. On failure it returns an empty distribution.

## Dice walkthrough

```cpp
auto face_hash = [](int face) { return face; };
auto sum_faces = [](auto*, const odds::EntryUint64<int, int>& a,
                    const odds::EntryUint64<int, int>& b) {
    const int next = a.data + b.data;
    return std::vector<odds::EntryUint64<int, int>>{{next, next, 1}};
};
odds::OddsUint64<int, int, decltype(face_hash), odds::IdentityCopy, odds::NoHook,
                 odds::NoHook, decltype(sum_faces)>
    die{face_hash, {}, {}, {}, sum_faces};
for (int face = 1; face <= 6; ++face) {
    die.add(face, 1);
}
auto sums = die.copy();
sums.convolve(die, die);  // 3d6, total 216
```
