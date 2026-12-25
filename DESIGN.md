# Design

`odds` stores a sparse discrete weighted set: one support point per hash key, with mass in a concrete weight type (`uint64`, `float64`, `long double`, or bigint).

## Object layout

Each `Odds*` value holds:

- a dense `entries` vector of live support points
- an open-addressed `HashIndex` from key `H` to a `uint32` position in `entries`
- `total`, the sum of entry weights
- hook objects stored by value

`HashIndex` is an implementation detail. The library is header-only, so the type is visible. User code looks up outcomes with `find`, `exists_hash`, and `exists_data`.

`Entry` caches `hash` so `add_entry`, merge, and convolution can reuse the key. The index is the lookup structure. `entries` is the storage. Iteration, reduce, scale, and sampling walk packed memory.

Hash-index delete swaps the last live entry into the vacated slot so `entries` stays dense.

## Hooks

`Hash`, `Copy`, `Combine`, `CombineInPlace`, `Convolve`, `ConvolveInPlace`, `Display`, and `KeyHash` are callable template parameters. Lambdas and function objects can inline. Missing combine or convolve hooks use `NoHook` and fail only when that path is used.

`CopyFn` clones a stored payload. Insert stores `copy_function(incoming)`. Implicit copy, copy-assignment, `copy()`, and internal snapshots apply `copy_function` again to each stored payload so pointer payloads stay detached. Combine and combine-in-place collisions clone both the stored payload and the incoming payload through `CopyFn` before the hook, then store the hook result through `CopyFn`. Move transfers ownership. The hook must be idempotent with respect to stored values: applying it to data already stored through `CopyFn` must leave that payload equivalent. A `shared_ptr` clone is valid; a transform such as `s + "!"` is not.

`KeyHash` defaults to `std::hash<H>`. Custom key types supply their own hasher.

## Weight rules

- `uint64` add and scale refuse overflow. A failed mutation leaves the distribution unchanged.
- `float64` and `long double` refuse NaN, Inf, and negative mass. Negative mass returns `negative_weight`.
- bigint mass is exact and unsigned. Convolution stays in `BigInt`.
- `uint64` convolution and `extend_odds` use `BigInt` intermediates, then narrow. A finished weight that does not fit in `uint64` is refused.
- `scale(0)` clears the distribution on every backend: no entries, `total == 0`. `scale(1)` leaves entries unchanged.
- `Error::nil_hash_function` and `Error::nil_entry` are reserved and unused. Hash is required at construction. `error_string` still names every `Error` value.

## add_odds

- `uint64` and bigint use the rescale model. Let `g = gcd(other.total, weight)`. Scale the receiver by `other.total / g`, then add each `other` entry scaled by `weight / g`. Existing weights can change.
- `float64` and `long double` use the inject model. Add `other` scaled by `weight / other.total`. Do not rescale the receiver.
- `replace_*_with_odds` is remove plus `add_odds` at the removed mass. Integer replace can change surviving weights. Float replace leaves them unchanged.

## Reduce

- `uint64` and bigint: divide every weight and `total` by the GCD of entry masses.
- `float64` and `long double`: scale so the geometric mean of the smallest and largest positive weights is 1.
- `reduce` and `reduce_parallel` return `Self&`. Float reduce that cannot produce finite scaled weights leaves the distribution unchanged.

## Convolution

Convolution left-folds operands through `convolve_function`. Each hook call receives both parent entries cloned through `CopyFn`. Child mass uses deferred `localSum` scaling: a running factor, lazy per-entry scale indices, one final scale pass, then reduce. The live distribution is not rescaled on every pair.

Integer backends accumulate child mass in `BigInt`, apply deferred `localSum` scaling, GCD-reduce, then narrow `uint64` results. A finished `uint64` weight that still does not fit is refused. Bigint convolution stays in `BigInt`.

Float convolution scales a pair when `localSum > 1 + 1e-12`. Long-double convolution uses `1e-15`.

`convolve_in_place` left-folds the same way through `convolve_in_place_hook`. Each step snapshots the previous result as the left operand, cloning each stored payload through `CopyFn`, clears the working copy, and lets the hook write children into that receiver. Each hook call clones both parent entries through `CopyFn`. The original distribution is replaced only after every operand succeeds. The hook returns `Status`. A failed status aborts the call and leaves the original distribution unchanged.

A call with no operands returns `empty_operands`. A missing hook returns `nil_convolve_function` or `nil_convolve_in_place`. After those checks, an empty receiver or operand, or one with total mass 0, returns `zero_total` and leaves the distribution unchanged.

## Sampling

`sample(engine)` draws in proportion to mass. `sample()` uses a thread-local `std::mt19937_64`. That generator is not cryptographic. Integer sample returns empty when the distribution is empty or total mass is 0. Float sample also returns empty when `total()` is not positive and finite.

## Translate and extend

`translate` maps payloads and keys into a new hash-only distribution of the same weight type. Each map call receives the source entry cloned through `CopyFn`. On failure it returns an empty distribution.

`extend_odds` and `extend_odds_parallel` honor `add_combine` and `add_combine_in_place`. `OddsFlags::convolve_in_place` is a reserved bit and is ignored.

## Tests, examples, and benchmarks

Sanity tests live under `tests/`. Markdown usage pages live under `examples/`, one per weight backend. Speed checks live under `benchmarks/`, with large convolution as the main case. Dice convolution benches default to mixed d4–d20 rolls.
