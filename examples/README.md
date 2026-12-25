# Examples

These pages are Markdown walkthroughs. Each backend page shows every public method on that distribution type.

| Backend | Page |
|---------|------|
| `OddsUint64` | [uint64.md](uint64.md) |
| `OddsFloat64` | [float64.md](float64.md) |
| `OddsLongDouble` | [long_double.md](long_double.md) |
| `OddsBigInt` | [bigint.md](bigint.md) |

Shared types used by every backend are below. Include the umbrella header:

```cpp
#include <odds/odds.hpp>
```

## Status and errors

Mutating methods return `Status`. Remove methods return a mass result with a `Status` and the removed mass.

```cpp
odds::Status status = dist.add("heads", 1);
if (!status.ok()) {
    std::cerr << odds::error_string(status.error) << '\n';
}

if (!status) {  // Status converts to bool
    // failed
}
```

`error_string` returns a stable name for every `Error` value: `ok`, `nil_hash_function`, `nil_entry`, `nil_combine_function`, `nil_combine_in_place`, `nil_convolve_function`, `nil_convolve_in_place`, `uint64_overflow`, `non_finite_float`, `negative_weight`, `zero_weight`, `zero_total`, `empty_operands`, `invalid_argument`.

`nil_hash_function` and `nil_entry` are reserved and unused. Hash is required at construction. `negative_weight` is for floating mass. `BigInt` is unsigned.

```cpp
odds::MassResult removed = uint_dist.remove_hash("heads");
odds::FloatMassResult float_removed = float_dist.remove_hash("heads");
odds::LongDoubleMassResult long_removed = long_dist.remove_hash("heads");
odds::BigIntMassResult bigint_removed = bigint_dist.remove_hash("heads");

if (removed.status.ok()) {
    std::cout << removed.mass << '\n';
}
```

## Hooks

Construction takes a required hash hook. Other hooks default to identity copy, `NoHook`, default display, and `std::hash<H>`.

```cpp
odds::IdentityHash identity;          // payload is also the key
odds::IdentityCopy copy;              // store payload unchanged
odds::DefaultDisplay display;         // operator<< when available
odds::NoHook missing;                 // unset combine / convolve hook

static_assert(!odds::hook_present_v<odds::NoHook>);
```

`CopyFn` clones a stored payload on insert, on copy, and whenever a stored payload is duplicated. Implicit copy and copy-assignment clone through `CopyFn`. Move transfers ownership. It must be safe to apply `CopyFn` to data already stored through `CopyFn`. Use a clone such as a `shared_ptr` copy, not a transform such as `s + "!"`.

Combine hooks take `(existing, incoming)` payloads cloned through `CopyFn`. `ConvolveFn` takes `(Odds*, const Entry&, const Entry&)` and returns child entries. `ConvolveInPlaceFn` takes the same pair, writes into the receiver, and returns `Status`. Both convolution hooks receive parent entries cloned through `CopyFn`.

`H` must be equality-comparable. If `H` has no `std::hash`, pass a `KeyHash` as the last template argument. See the backend pages for a custom hasher.

## Flags

`extend_odds` and `extend_odds_parallel` take `OddsFlags`:

```cpp
odds::OddsFlags flags = odds::OddsFlags::add_combine | odds::OddsFlags::add_combine_in_place;
if (odds::has_flag(flags, odds::OddsFlags::add_combine)) {
    // combine payloads on collision
}
```

| Flag | Role |
|------|------|
| `add_default` | Collision keeps existing payload |
| `add_combine` | Collision uses `combine_function` |
| `add_combine_in_place` | Collision uses `combine_in_place` |
| `convolve_in_place` | Reserved flag bit. Unused by `extend_odds` |

`AddMode` (`weight_only`, `combine`, `combine_in_place`) is the matching collision policy used by add and merge.

## Lookup helpers users call

`HashIndex` is the internal key-to-slot table. The library is header-only, so the type is visible through the backend headers. User code looks up outcomes with `find`, `exists_hash`, and `exists_data` on the distribution.
