# Changelog

## 0.1.1 — 2026-12-27

### Fixed

- `OddsBigInt::weight_as_percent` scales exact mass by 100 before converting to `double`, and uses a scale-safe `bigint_ratio_as_double` helper so huge masses no longer overflow or underflow to non-finite percentages ([#38](https://github.com/flywingedai/odds/issues/38), [#39](https://github.com/flywingedai/odds/pull/39)).

### Added

- Public `bigint_ratio_as_double` for IEEE binary64 ratio rounding from exact unsigned `BigInt` operands ([#39](https://github.com/flywingedai/odds/pull/39)).

## 0.1.0 — 2026-12-25

Internal release for use before a public 1.0.0.

### Fixed

- `convolve_in_place` replaces the original support, left-folds operands, and leaves the distribution unchanged when a hook write fails (#2).
- `scale(0)` clears every backend: no entries and `total == 0` (#3).
- Implicit copy, copy-assignment, `extend`, `extend_parallel`, and `convolve_in_place` snapshots clone stored payloads through `CopyFn` (#4).
- `convolve` and `convolve_in_place` return `zero_total` when the receiver or any operand is empty or has total mass 0 (#6).
- Hash keys no longer need a default constructor (#7).
- Constructors and 128-bit arithmetic build warning-clean under `-Wall -Wextra -Wpedantic` (#8).
- `odds/version.hpp` ships in the public include tree so `#include <odds/odds.hpp>` works with `-Iinclude` alone (#24).
- `convolve` and `convolve_in_place` clone both parent entries through `CopyFn` before each hook call (#28).
- `first()` returns `std::optional<D>` so empty distributions yield `std::nullopt` and `D` need not be default-constructible (#25).
- `translate` clones each source entry through `CopyFn` before the map call (#32).
- Combine and combine-in-place collisions clone both payloads through `CopyFn` before the hook and store the result through `CopyFn` (#33).
- `ConvolveInPlaceFn` returns `Status`. A failed hook write fails `convolve_in_place` and leaves the original distribution unchanged (#34).

### Changed

- `CopyFn` is documented as a clone of stored payloads and must be idempotent on values already stored through `CopyFn` (#5).
- Integer `add_odds` / `replace_*` rescale the receiver; float backends inject scaled mass without rescaling (#9).
- Public docs and comments match the frozen API, including reserved unused error codes and flags (#10).

### Added

- Tests covering public methods and main error paths on all four backends (#11).
- Project version `0.1.0` and public `odds/version.hpp`.
- Install/export so consumers can `find_package(odds)` and link `odds::odds`.
- Optional tests and benchmarks, off by default when consumed via `add_subdirectory`.
- GitHub Actions CI on GCC and Clang.
- `Threads::Threads` on the interface target for parallel helpers.
- CI installs the library and builds a `find_package(odds)` consumer (#26).
