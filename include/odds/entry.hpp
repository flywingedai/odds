#pragma once

#include "odds/bigint.hpp"
#include "odds/error.hpp"
#include "odds/hooks.hpp"

#include <concepts>
#include <cstdint>
#include <sstream>
#include <string>
#include <utility>

namespace odds {

/// One support point: cached hash key, outcome payload, and `uint64` mass.
template <class D, class H>
struct EntryUint64 {
    H hash;
    D data;
    std::uint64_t weight;
};

/// One support point with `float64` mass.
template <class D, class H>
struct EntryFloat64 {
    H hash;
    D data;
    double weight;
};

/// One support point with `long double` mass.
template <class D, class H>
struct EntryLongDouble {
    H hash;
    D data;
    long double weight;
};

/// One support point with arbitrary-precision integer mass.
template <class D, class H>
struct EntryBigInt {
    H hash;
    D data;
    BigInt weight;
};

/// Build an entry from a known hash. Does not recompute the key.
template <class D, class H>
EntryUint64<D, H> make_entry_uint64(H hash, D data, std::uint64_t weight) {
    return EntryUint64<D, H>{std::move(hash), std::move(data), weight};
}

/// Build an entry by hashing `data`.
template <class D, class H, class HashFn>
    requires std::invocable<HashFn&, const D&>
EntryUint64<D, H> make_entry_uint64(HashFn& hash, D data, std::uint64_t weight) {
    H key = hash(data);
    return EntryUint64<D, H>{std::move(key), std::move(data), weight};
}

/// Clone an entry payload through `copy`. `copy` defaults to identity.
template <class D, class H, class CopyFn = IdentityCopy>
EntryUint64<D, H> copy_entry_uint64(const EntryUint64<D, H>& entry, CopyFn copy = {}) {
    return EntryUint64<D, H>{entry.hash, copy(entry.data), entry.weight};
}

/// Format an entry for debugging.
template <class D, class H, class DisplayFn = DefaultDisplay>
std::string entry_uint64_string(const EntryUint64<D, H>& entry, DisplayFn display = {}) {
    std::ostringstream out;
    out << "EntryUint64{hash:" << entry.hash << " data:" << display(entry.data)
        << " weight:" << entry.weight << "}";
    return out.str();
}

/// Build a float entry from a known hash. Does not validate `weight`;
/// `OddsFloat64::add` / `add_entry` refuse NaN, Inf, and negative mass.
template <class D, class H>
EntryFloat64<D, H> make_entry_float64(H hash, D data, double weight) {
    return EntryFloat64<D, H>{std::move(hash), std::move(data), weight};
}

/// Build a float entry by hashing `data`. Does not validate `weight`.
template <class D, class H, class HashFn>
    requires std::invocable<HashFn&, const D&>
EntryFloat64<D, H> make_entry_float64(HashFn& hash, D data, double weight) {
    H key = hash(data);
    return EntryFloat64<D, H>{std::move(key), std::move(data), weight};
}

/// Clone a float entry payload through `copy`. `copy` defaults to identity.
template <class D, class H, class CopyFn = IdentityCopy>
EntryFloat64<D, H> copy_entry_float64(const EntryFloat64<D, H>& entry, CopyFn copy = {}) {
    return EntryFloat64<D, H>{entry.hash, copy(entry.data), entry.weight};
}

/// Format a float entry for debugging.
template <class D, class H, class DisplayFn = DefaultDisplay>
std::string entry_float64_string(const EntryFloat64<D, H>& entry, DisplayFn display = {}) {
    std::ostringstream out;
    out << "EntryFloat64{hash:" << entry.hash << " data:" << display(entry.data)
        << " weight:" << entry.weight << "}";
    return out.str();
}

/// Build a long double entry from a known hash. Does not validate `weight`;
/// `OddsLongDouble::add` / `add_entry` refuse NaN, Inf, and negative mass.
template <class D, class H>
EntryLongDouble<D, H> make_entry_long_double(H hash, D data, long double weight) {
    return EntryLongDouble<D, H>{std::move(hash), std::move(data), weight};
}

/// Build a long double entry by hashing `data`. Does not validate `weight`.
template <class D, class H, class HashFn>
    requires std::invocable<HashFn&, const D&>
EntryLongDouble<D, H> make_entry_long_double(HashFn& hash, D data, long double weight) {
    H key = hash(data);
    return EntryLongDouble<D, H>{std::move(key), std::move(data), weight};
}

/// Clone a long double entry payload through `copy`. `copy` defaults to identity.
template <class D, class H, class CopyFn = IdentityCopy>
EntryLongDouble<D, H> copy_entry_long_double(const EntryLongDouble<D, H>& entry,
                                            CopyFn copy = {}) {
    return EntryLongDouble<D, H>{entry.hash, copy(entry.data), entry.weight};
}

/// Format a long double entry for debugging.
template <class D, class H, class DisplayFn = DefaultDisplay>
std::string entry_long_double_string(const EntryLongDouble<D, H>& entry,
                                     DisplayFn display = {}) {
    std::ostringstream out;
    out << "EntryLongDouble{hash:" << entry.hash << " data:" << display(entry.data)
        << " weight:" << entry.weight << "}";
    return out.str();
}

/// Build a bigint entry from a known hash.
template <class D, class H>
EntryBigInt<D, H> make_entry_bigint(H hash, D data, BigInt weight) {
    return EntryBigInt<D, H>{std::move(hash), std::move(data), std::move(weight)};
}

/// Build a bigint entry by hashing `data`.
template <class D, class H, class HashFn>
    requires std::invocable<HashFn&, const D&>
EntryBigInt<D, H> make_entry_bigint(HashFn& hash, D data, BigInt weight) {
    H key = hash(data);
    return EntryBigInt<D, H>{std::move(key), std::move(data), std::move(weight)};
}

/// Clone a bigint entry payload through `copy`. Weight is cloned by value.
template <class D, class H, class CopyFn = IdentityCopy>
EntryBigInt<D, H> copy_entry_bigint(const EntryBigInt<D, H>& entry, CopyFn copy = {}) {
    return EntryBigInt<D, H>{entry.hash, copy(entry.data), entry.weight};
}

/// Format a bigint entry for debugging.
template <class D, class H, class DisplayFn = DefaultDisplay>
std::string entry_bigint_string(const EntryBigInt<D, H>& entry, DisplayFn display = {}) {
    std::ostringstream out;
    out << "EntryBigInt{hash:" << entry.hash << " data:" << display(entry.data)
        << " weight:" << bigint_string(entry.weight) << "}";
    return out.str();
}

}  // namespace odds
