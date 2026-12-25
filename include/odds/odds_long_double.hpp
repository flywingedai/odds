#pragma once

#include "odds/entry.hpp"
#include "odds/error.hpp"
#include "odds/flags.hpp"
#include "odds/hash_index.hpp"
#include "odds/hooks.hpp"
#include "odds/long_double_arith.hpp"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace odds {

/// Sparse weighted distribution with approximate `long double` mass.
///
/// One entry per hash key. `total()` is the sum of entry weights. Not safe for
/// concurrent use.
template <class D, HashKey H, class HashFn, class CopyFn = IdentityCopy,
          class CombineFn = NoHook, class CombineInPlaceFn = NoHook,
          class ConvolveFn = NoHook, class ConvolveInPlaceFn = NoHook,
          class DisplayFn = DefaultDisplay,
          class KeyHash = DefaultKeyHash<H>>
class OddsLongDouble {
public:
    using Entry = EntryLongDouble<D, H>;
    using Self = OddsLongDouble;

    /// Construct an empty distribution. `hash` is required.
    explicit OddsLongDouble(HashFn hash, CopyFn copy = {}, CombineFn combine = {},
                        CombineInPlaceFn combine_in_place = {},
                        ConvolveFn convolve = {},
                        ConvolveInPlaceFn convolve_in_place = {},
                        DisplayFn display = {}, KeyHash key_hash = {})
        : hash_function(std::move(hash)),
          copy_function(std::move(copy)),
          combine_function(std::move(combine)),
          combine_in_place(std::move(combine_in_place)),
          convolve_function(std::move(convolve)),
          convolve_in_place_hook(std::move(convolve_in_place)),
          display_function(std::move(display)),
          key_hash(std::move(key_hash)),
          index_(this->key_hash) {}

    /// Copy constructor. Each stored payload is cloned through `copy_function`.
    OddsLongDouble(const OddsLongDouble& other)
        : OddsLongDouble(other.hash_function, other.copy_function, other.combine_function,
                         other.combine_in_place, other.convolve_function,
                         other.convolve_in_place_hook, other.display_function, other.key_hash) {
        entries_.reserve(other.entries_.size());
        for (const Entry& entry : other.entries_) {
            entries_.push_back(copy_entry_long_double(entry, copy_function));
            index_.insert(entry.hash, static_cast<std::uint32_t>(entries_.size() - 1));
        }
        total_ = other.total_;
    }

    /// Move constructor. Transfers stored payloads.
    OddsLongDouble(OddsLongDouble&&) = default;

    /// Copy assignment. Each stored payload is cloned through `copy_function`.
    OddsLongDouble& operator=(const OddsLongDouble& other) {
        if (this != &other) {
            *this = OddsLongDouble(other);
        }
        return *this;
    }

    /// Move assignment. Transfers stored payloads.
    OddsLongDouble& operator=(OddsLongDouble&& other) {
        if (this != &other) {
            std::destroy_at(this);
            std::construct_at(this, std::move(other));
        }
        return *this;
    }

    /// Empty distribution with the same hooks and no entries.
    Self as_reference() const {
        return Self{hash_function, copy_function, combine_function, combine_in_place,
                    convolve_function, convolve_in_place_hook, display_function,
                    key_hash};
    }

    /// Deep copy. Each stored payload is cloned through `copy_function`.
    Self copy() const { return *this; }

    /// Drop every entry and set `total()` to 0. Hooks stay in place.
    Self& clear() {
        entries_.clear();
        index_.clear();
        total_ = 0;
        return *this;
    }

    /// Insert `data` or, on hash collision, add `weight` and keep existing data.
    Status add(D data, long double weight) {
        H key = hash_function(data);
        return add_hashed(std::move(key), std::move(data), weight, AddMode::weight_only);
    }

    /// Insert or merge using `entry.hash`. Same collision and copy rules as `add`.
    Status add_entry(const Entry& entry) {
        return add_hashed(entry.hash, entry.data, entry.weight, AddMode::weight_only);
    }

    /// Like `add`, but on collision merge data with `combine_function`.
    /// Each hook call receives both payloads cloned through `CopyFn`.
    Status add_combine(D data, long double weight) {
        H key = hash_function(data);
        return add_hashed(std::move(key), std::move(data), weight, AddMode::combine);
    }

    /// Like `add_entry`, but on collision merge data with `combine_function`.
    Status add_entry_combine(const Entry& entry) {
        return add_hashed(entry.hash, entry.data, entry.weight, AddMode::combine);
    }

    /// Like `add`, but on collision store `combine_in_place(existing, incoming)`.
    /// Each hook call receives both payloads cloned through `CopyFn`.
    Status add_combine_in_place(D data, long double weight) {
        H key = hash_function(data);
        return add_hashed(std::move(key), std::move(data), weight, AddMode::combine_in_place);
    }

    /// Like `add_entry`, but on collision store `combine_in_place`.
    Status add_entry_combine_in_place(const Entry& entry) {
        return add_hashed(entry.hash, entry.data, entry.weight, AddMode::combine_in_place);
    }

    /// Inject `other` scaled by `weight / other.total()`. This distribution is not rescaled.
    Status add_odds(const Self& other, long double weight);

    /// Remove the entry for `key` and return its mass. Missing keys return 0.
    LongDoubleMassResult remove_hash(const H& key);

    /// Remove by `hash_function(data)`.
    LongDoubleMassResult remove_data(const D& data) { return remove_hash(hash_function(data)); }

    /// Remove by `entry.hash`.
    LongDoubleMassResult remove_entry(const Entry& entry) { return remove_hash(entry.hash); }

    /// Remove every key present in `subset`. Returns the mass removed from this object.
    LongDoubleMassResult remove_subset(const Self& subset);

    /// Remove keys in `subset`, then inject `replacement` at the removed mass. Surviving weights stay unchanged.
    /// Fails when the removed mass is 0.
    Status replace_subset_with_odds(const Self& subset, const Self& replacement);

    /// Remove `key`, then inject `replacement` at the removed mass. Surviving weights stay unchanged.
    /// Fails when the removed mass is 0.
    Status replace_hash_with_odds(const H& key, const Self& replacement);

    /// Like `replace_hash_with_odds`, keyed by `hash_function(data)`.
    Status replace_data_with_odds(const D& data, const Self& replacement);

    /// Like `replace_hash_with_odds`, keyed by `entry.hash`.
    Status replace_entry_with_odds(const Entry& entry, const Self& replacement);

    /// Remove keys in `subset`, then add `data` with the removed mass.
    /// Fails when the removed mass is 0.
    Status replace_subset_with_data(const Self& subset, D data);

    /// Remove `key`, then add `data` with the removed mass.
    /// Fails when the removed mass is 0.
    Status replace_hash_with_data(const H& key, D data);

    /// Like `replace_hash_with_data`, keyed by `entry.hash`.
    Status replace_entry_with_data(const Entry& entry, D data);

    /// Remove `hash_function(remove)` and add `replace` with that mass.
    Status replace_data_with_data(const D& remove, D replace);

    /// Multiply every weight and `total()` by `factor`. `scale(0)` clears the distribution.
    Status scale(long double factor);

    /// Scale so the geometric mean of the smallest and largest positive weights is 1.
    /// Returns `Self&`. On failure, leaves the distribution unchanged.
    Self& reduce();

    /// Parallel span reduce. `workers == 0` uses hardware concurrency.
    /// On failure, leaves the distribution unchanged.
    Self& reduce_parallel(unsigned workers = 0);

    /// Merge each operand into this distribution. Collision keeps existing data.
    template <class... Others>
    Status merge(const Others&... others) {
        return merge_with(AddMode::weight_only, others...);
    }

    /// Like `merge`, but on collision merge data with `combine_function`.
    /// Each hook call receives both payloads cloned through `CopyFn`.
    template <class... Others>
    Status merge_combine(const Others&... others) {
        return merge_with(AddMode::combine, others...);
    }

    /// Like `merge`, but on collision store `combine_in_place(existing, incoming)`.
    /// Each hook call receives both payloads cloned through `CopyFn`.
    template <class... Others>
    Status merge_combine_in_place(const Others&... others) {
        return merge_with(AddMode::combine_in_place, others...);
    }

    /// Left-fold convolution with deferred `localSum` scaling, then reduce.
    /// A pair scales when `localSum > 1 + 1e-15`. Each hook call receives both
    /// parent entries cloned through `CopyFn`. No operands returns
    /// `empty_operands`. A missing hook returns `nil_convolve_function`. An
    /// empty receiver or operand, or one with total mass 0, returns
    /// `zero_total` and leaves the distribution unchanged.
    template <class... Others>
    Status convolve(const Others&... others);

    /// Pairwise in-place convolution through `convolve_in_place_hook`.
    /// Works on a copy, clears the working receiver before each pairwise step,
    /// and commits only on success. Each hook call receives both parent
    /// entries cloned through `CopyFn`. The hook writes children into the
    /// receiver and returns `Status`. A failed status fails the call and leaves
    /// the original distribution unchanged. No operands returns
    /// `empty_operands`. A missing hook returns `nil_convolve_in_place`. An
    /// empty receiver or operand, or one with total mass 0, returns
    /// `zero_total` and leaves the distribution unchanged.
    template <class... Others>
    Status convolve_in_place(const Others&... others);

    /// Map each payload, rehash, and merge collisions by summing weights.
    template <class MapFn>
    Status extend(MapFn map);

    /// Replace each entry with a child distribution, then merge scaled children.
    /// `add_combine` and `add_combine_in_place` select the collision policy.
    /// Combine collisions clone both payloads through `CopyFn` before the hook.
    /// `convolve_in_place` is reserved and ignored.
    template <class FanFn>
    Status extend_odds(FanFn fan, OddsFlags flags = OddsFlags::add_default);

    /// Parallel `extend`. `workers == 0` uses hardware concurrency.
    template <class MapFn>
    Status extend_parallel(MapFn map, unsigned workers = 0);

    /// Parallel `extend_odds`. `workers == 0` uses hardware concurrency.
    /// `convolve_in_place` is reserved and ignored.
    template <class FanFn>
    Status extend_odds_parallel(FanFn fan, OddsFlags flags = OddsFlags::add_default,
                                unsigned workers = 0);

    /// Drop entries for which `pred` is true.
    template <class Pred>
    Self& remove_condition(Pred pred);

    /// Partition entries by the first matching predicate. Unmatched entries go last.
    template <class... Preds>
    std::vector<Self> split_by_conditions(Preds... preds) const;

    /// Sum of weights for entries matching `pred`.
    template <class Pred>
    long double condition_weight(Pred pred) const;

    /// True when every entry matches `pred`. Empty distributions return true.
    template <class Pred>
    bool condition_all_true(Pred pred) const;

    /// True when no entry matches `pred`. Empty distributions return true.
    template <class Pred>
    bool condition_all_false(Pred pred) const;

    /// Mass-proportional draw using `rng`. Empty when the distribution is empty
    /// or `total()` is not positive and finite.
    template <class URBG>
    std::optional<Entry> sample(URBG& rng) const;

    /// Mass-proportional draw using a thread-local `std::mt19937_64`.
    /// Not cryptographic. Prefer `sample(engine)` for reproducible runs.
    std::optional<Entry> sample() const;

    /// Payload of the first stored entry, cloned through `CopyFn`. Empty when
    /// there are no entries. Not a statistical draw.
    std::optional<D> first() const {
        return entries_.empty() ? std::nullopt
                                : std::optional<D>{copy_function(entries_.front().data)};
    }

    /// Sorted presentation using ascending weight.
    std::string to_string() const;

    /// True when an entry is stored under `key`.
    bool exists_hash(const H& key) const { return index_.find(key).has_value(); }

    /// True when an entry exists for `hash_function(data)`.
    bool exists_data(const D& data) const { return exists_hash(hash_function(data)); }

    /// Pointers to entries ordered by `cmp(a, b) < 0`.
    template <class Cmp>
    std::vector<const Entry*> sorted_entries(Cmp cmp) const;

    /// Entry with smallest or largest weight. Empty when there are no entries.
    std::optional<Entry> min_entry() const;
    std::optional<Entry> max_entry() const;

    /// `100 * weight / total`, or 0 when `total == 0`.
    long double weight_as_percent(long double weight) const;

    /// Recompute hashes from payload and merge collisions by summing weights.
    Status update_hashes();

    /// `(hash, weight)` pairs in entry-storage order.
    std::vector<std::pair<H, long double>> hash_weights() const;

    /// Map payloads and keys into a new distribution of the same weight type.
    /// Each map call receives the source entry cloned through `CopyFn`.
    /// On failure, returns an empty distribution.
    template <class D2, HashKey H2, class MapFn, class HashFn2>
    auto translate(MapFn map, HashFn2 hash) const
        -> OddsLongDouble<D2, H2, HashFn2>;

    /// Return the entry for `key`, or `nullptr` if absent.
    const Entry* find(const H& key) const {
        const auto slot = index_.find(key);
        if (!slot) {
            return nullptr;
        }
        return &entries_[*slot];
    }

    /// Number of live entries.
    std::size_t size() const { return entries_.size(); }

    HashFn hash_function;
    CopyFn copy_function;
    CombineFn combine_function;
    CombineInPlaceFn combine_in_place;
    ConvolveFn convolve_function;
    ConvolveInPlaceFn convolve_in_place_hook;
    DisplayFn display_function;
    KeyHash key_hash;

    /// Live support points in dense storage order.
    const std::vector<Entry>& entries() const { return entries_; }

    /// Sum of entry weights.
    long double total() const { return total_; }

private:
    std::vector<Entry> entries_;
    HashIndex<H, KeyHash> index_;
    long double total_ = 0.0;
    Status add_hashed(H key, D incoming, long double weight, AddMode mode);
    Status insert(H key, D incoming, long double weight);
    Status collide(std::uint32_t entry_index, D incoming, long double weight, AddMode mode);
    Status add_scaled_entry(const Entry& entry, long double factor, AddMode mode);
    template <class... Others>
    Status merge_with(AddMode mode, const Others&... others);
    void erase_at(std::uint32_t entry_index);
    void rebuild_index();
    static AddMode mode_from_flags(OddsFlags flags);
    static unsigned resolve_workers(unsigned workers, std::size_t n);
};

/// Ascending `long double` weight order.
template <class D, class H>
int sort_weight_asc_long_double(const EntryLongDouble<D, H>& a, const EntryLongDouble<D, H>& b) {
    if (a.weight < b.weight) {
        return -1;
    }
    if (a.weight > b.weight) {
        return 1;
    }
    return 0;
}

/// Descending `long double` weight order.
template <class D, class H>
int sort_weight_desc_long_double(const EntryLongDouble<D, H>& a, const EntryLongDouble<D, H>& b) {
    return sort_weight_asc_long_double(b, a);
}

}  // namespace odds

#include "odds/odds_long_double_impl.hpp"
