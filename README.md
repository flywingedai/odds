# odds

`odds` is a header-only C++20 library for discrete weighted outcome distributions. Each distribution stores one support point per hash key. Mass is one of four concrete weight types:

- `OddsUint64` — exact `uint64` mass; overflow is refused
- `OddsFloat64` — `float64` mass; NaN, Inf, and negative weights are refused
- `OddsLongDouble` — `long double` mass; same refusal rules as `float64`
- `OddsBigInt` — exact arbitrary-precision integer mass

The library is meant for large enumerations: branching game trees, dice combinations, and other sparse histograms where masses multiply and merge. Payload type `D` is stored by value. For large payloads, store a handle (`std::shared_ptr`, arena index, or ID) as `D` and clone that handle in `CopyFn` so copies detach the payload.

`Odds` values are not safe for concurrent use. Parallel helpers require the caller to keep payload operations race-free.

Requires GCC or Clang on Linux and C++20.

## Build and test

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`make test` runs the same configure, build, and CTest steps. Tests and benchmarks build by default when this repository is the top-level project. Pass `-DODDS_BUILD_TESTS=OFF` or `-DODDS_BUILD_BENCHMARKS=OFF` to skip them.

## Install

```bash
cmake -S . -B build -DCMAKE_INSTALL_PREFIX=/usr/local
cmake --build build
cmake --install build
```

`make install` installs into the default prefix.

## Consume

Add this repository as a subdirectory. Tests and benchmarks stay off unless requested:

```cmake
add_subdirectory(path/to/odds)
target_link_libraries(my_app PRIVATE odds::odds)
```

Or use an installed package:

```cmake
find_package(odds 0.1.0 REQUIRED)
target_link_libraries(my_app PRIVATE odds::odds)
```

Include the umbrella header or a single backend. The public `include/` tree is self-contained, including `odds/version.hpp` (`ODDS_VERSION` is `"0.1.0"`):

```cpp
#include <odds/odds.hpp>
#include <odds/odds_uint64.hpp>
```

## Quick start

```cpp
#include <odds/odds.hpp>

auto hash = [](const std::string& s) { return s; };
auto o = odds::make_uint64<std::string, std::string>(hash);
o.add("heads", 1);
o.add("tails", 1);
o.reduce();
for (const auto& entry : o.entries()) {
    // entry.data, entry.weight
}
```

`add` accepts weight `0`. On hash collision, `add` sums weights and keeps the existing payload. `add_combine` also merges payloads with `combine_function`. `add_combine_in_place` stores the `Data` returned by `combine_in_place`. Each combine hook call receives both payloads cloned through `CopyFn`. The hook result is stored through `CopyFn`.

`add` stores `copy_function(Data)`. Implicit copy, copy-assignment, `copy()`, and every other duplication of a stored payload clone through the same hook. Move transfers ownership. `CopyFn` must clone a stored value: applying it again to data already stored through `CopyFn` must leave that payload equivalent. A `shared_ptr` clone is valid; a transform such as `s + "!"` is not. The default `IdentityCopy` stores `Data` unchanged.

## Examples

Markdown walkthroughs live in [`examples/`](examples/README.md). Each page shows every public method on that backend:

- [`OddsUint64`](examples/uint64.md)
- [`OddsFloat64`](examples/float64.md)
- [`OddsLongDouble`](examples/long_double.md)
- [`OddsBigInt`](examples/bigint.md)

## Hooks

Construction takes a required `HashFn` (`D -> H`) and optional hooks:

| Hook | Role |
|------|------|
| `CopyFn` | Clone stored payload on insert, copy, every other duplication, and before each combine hook. Must be idempotent on stored values |
| `CombineFn` | Merge payloads on `*_combine` collision. Receives both payloads cloned through `CopyFn` |
| `CombineInPlaceFn` | Merge payloads and return the stored `Data`. Receives both payloads cloned through `CopyFn` |
| `ConvolveFn` | `(Odds*, const Entry&, const Entry&) -> vector<Entry>` |
| `ConvolveInPlaceFn` | `(Odds*, const Entry&, const Entry&) -> void` or `Status` |
| `DisplayFn` | Payload to string for `to_string()` |
| `KeyHash` | Bucket hash for `H`. Defaults to `std::hash<H>` |

`H` must be equality-comparable. If `H` has no `std::hash`, supply `KeyHash`.

## Sampling

`sample()` draws in proportion to mass using a thread-local `std::mt19937_64`. That generator is not cryptographic. For reproducible runs, pass your own engine:

```cpp
std::mt19937_64 rng{seed};
auto drawn = o.sample(rng);
```

Empty distributions, or float distributions with non-positive or non-finite total, return `std::nullopt`.

## Errors

Mutating methods return `Status`. Check `status.ok()` or `status.error`. `error_string(error)` returns a stable name. Failed operations leave the distribution unchanged unless a method documents otherwise.

`Error::nil_hash_function` and `Error::nil_entry` are reserved and unused. Hash is required at construction. `Error::negative_weight` is for floating mass; `BigInt` is unsigned. `OddsFlags::convolve_in_place` is a reserved flag bit unused by `extend_odds`.

## Convolution and extend

`convolve` left-folds operands through `convolve_function`. Integer backends accumulate child mass in `BigInt`, apply deferred `localSum` scaling, GCD-reduce, then narrow `uint64` results. A finished `uint64` weight that still does not fit is refused. `float64` convolution scales a pair when `localSum > 1 + 1e-12`. `long double` uses `1e-15`. Each hook call receives both parent entries cloned through `CopyFn`. Children are stored through `CopyFn`.

`convolve_in_place` left-folds operands through `convolve_in_place_hook`. The implementation copies the distribution, clears the working copy before each pairwise step, and commits only on success. Each hook call receives both parent entries cloned through `CopyFn`. The hook writes children into the receiver, typically with `add`. Return that write's `Status` so a failed mutation fails the call and leaves the original distribution unchanged.

Both methods require at least one operand (`empty_operands` otherwise) and a present hook (`nil_convolve_function` or `nil_convolve_in_place`). The receiver and every operand must have non-empty support and positive total mass; otherwise the call returns `zero_total` and leaves the distribution unchanged. Those checks run after the empty-operand and missing-hook checks.

`extend` maps each payload, rehashes, and merges collisions by summing weights. `extend_odds` replaces each entry with a child distribution and merges scaled children.

## add_odds and replace

`add_odds(other, weight)` injects `other` at mass `weight`. Integer and float backends use different mass models.

`uint64` and bigint keep exact integer mass. Let `g = gcd(other.total(), weight)`. The receiver is scaled by `other.total() / g`, then each `other` entry is added scaled by `weight / g`. Existing weights can change. `{a:1}` plus `add_odds({x:2, y:2}, 2)` yields total `6` and `a` weight `2`.

`float64` and `long double` add `other` scaled by `weight / other.total()` onto the existing mass. The receiver is not rescaled. The same call on floats yields total `3` and leaves `a` at `1`.

`replace_*_with_odds` removes the selected mass, then calls `add_odds` with that mass. Integer replace can change surviving weights. Replacing `a` in `{a:1, b:1}` with a replacement of total mass `2` yields total `4` and `b` weight `2` on integers, and total `2` with `b` still `1` on floats.

## Scale

`scale(factor)` multiplies every weight and `total()`. `scale(0)` clears the distribution: no entries, `total == 0`. `scale(1)` leaves entries unchanged.

## Iteration

Use `entries()` for dense storage order, `find(key)` for lookup, `sorted_entries(cmp)` for ordered pointers, and `total()` / `size()` for aggregates. `first()` returns the first stored payload as `std::optional<D>`, cloned through `CopyFn`, or `std::nullopt` when empty. Do not assume `first()` is a statistical draw.

Layout and algorithm notes live in [`DESIGN.md`](DESIGN.md).
