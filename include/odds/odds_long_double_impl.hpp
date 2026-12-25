#pragma once

#include "odds/odds_long_double.hpp"

#include <cmath>
#include <type_traits>

namespace odds {

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
AddMode OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                   ConvolveInPlaceFn, DisplayFn, KeyHash>::mode_from_flags(OddsFlags flags) {
    if (has_flag(flags, OddsFlags::add_combine_in_place)) {
        return AddMode::combine_in_place;
    }
    if (has_flag(flags, OddsFlags::add_combine)) {
        return AddMode::combine;
    }
    return AddMode::weight_only;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
unsigned OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                    ConvolveInPlaceFn, DisplayFn, KeyHash>::resolve_workers(unsigned workers,
                                                                   std::size_t n) {
    if (n == 0) {
        return 1;
    }
    if (workers == 0) {
        workers = std::thread::hardware_concurrency();
    }
    if (workers == 0) {
        workers = 1;
    }
    if (workers > n) {
        workers = static_cast<unsigned>(n);
    }
    return workers;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::add_hashed(H key, D incoming,
                                                            long double weight,
                                                            AddMode mode) {
    if (auto slot = index_.find(key)) {
        return collide(*slot, std::move(incoming), weight, mode);
    }
    return insert(std::move(key), std::move(incoming), weight);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::insert(H key, D incoming,
                                                        long double weight) {
    const Status valid = validate_long_double_weight(weight);
    if (!valid) {
        return valid;
    }
    long double new_total = 0.0;
    if (!try_add_long_double(total_, weight, new_total)) {
        return Status{Error::non_finite_float};
    }
    Entry stored{key, copy_function(incoming), weight};
    const auto entry_index = static_cast<std::uint32_t>(entries_.size());
    entries_.push_back(std::move(stored));
    index_.insert(std::move(key), entry_index);
    total_ = new_total;
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::collide(std::uint32_t entry_index,
                                                         D incoming,
                                                         long double weight,
                                                         AddMode mode) {
    const Status valid = validate_long_double_weight(weight);
    if (!valid) {
        return valid;
    }
    Entry& existing = entries_[entry_index];

    if (mode == AddMode::combine_in_place && !hook_present_v<CombineInPlaceFn>) {
        return Status{Error::nil_combine_in_place};
    }
    if (mode == AddMode::combine && !hook_present_v<CombineFn>) {
        return Status{Error::nil_combine_function};
    }

    long double new_weight = 0.0;
    long double new_total = 0.0;
    if (!try_add_long_double(existing.weight, weight, new_weight) ||
        !try_add_long_double(total_, weight, new_total)) {
        return Status{Error::non_finite_float};
    }

    if (mode == AddMode::combine_in_place) {
        if constexpr (hook_present_v<CombineInPlaceFn>) {
            D existing_clone = copy_function(existing.data);
            D incoming_clone = copy_function(incoming);
            existing.data = copy_function(combine_in_place(existing_clone, incoming_clone));
        }
    } else if (mode == AddMode::combine) {
        if constexpr (hook_present_v<CombineFn>) {
            D existing_clone = copy_function(existing.data);
            D incoming_clone = copy_function(incoming);
            existing.data = copy_function(combine_function(existing_clone, incoming_clone));
        }
    }

    existing.weight = new_weight;
    total_ = new_total;
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
void OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                ConvolveInPlaceFn, DisplayFn, KeyHash>::erase_at(std::uint32_t entry_index) {
    const H key = entries_[entry_index].hash;
    index_.erase(key);
    const std::uint32_t last = static_cast<std::uint32_t>(entries_.size() - 1);
    if (entry_index != last) {
        entries_[entry_index] = std::move(entries_[last]);
        index_.set_index(entries_[entry_index].hash, entry_index);
    }
    entries_.pop_back();
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
void OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                ConvolveInPlaceFn, DisplayFn, KeyHash>::rebuild_index() {
    index_.clear();
    for (std::uint32_t i = 0; i < entries_.size(); ++i) {
        index_.insert(entries_[i].hash, i);
    }
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::add_scaled_entry(const Entry& entry,
                                                                  long double factor,
                                                                  AddMode mode) {
    long double scaled = 0.0;
    if (!try_mul_long_double(entry.weight, factor, scaled)) {
        return Status{Error::non_finite_float};
    }
    return add_hashed(entry.hash, entry.data, scaled, mode);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::scale(long double factor) {
    const Status valid = validate_long_double_weight(factor);
    if (!valid) {
        return valid;
    }
    if (factor == 0.0) {
        clear();
        return Status{};
    }
    if (factor == 1.0 || entries_.empty()) {
        return Status{};
    }

    long double new_total = 0.0;
    if (!try_mul_long_double(total_, factor, new_total)) {
        return Status{Error::non_finite_float};
    }
    for (const Entry& entry : entries_) {
        long double scaled = 0.0;
        if (!try_mul_long_double(entry.weight, factor, scaled)) {
            return Status{Error::non_finite_float};
        }
    }
    for (Entry& entry : entries_) {
        entry.weight *= factor;
    }
    total_ = new_total;
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::add_odds(const Self& other,
                                                          long double weight) {
    const Status valid = validate_long_double_weight(weight);
    if (!valid) {
        return valid;
    }
    if (weight == 0.0) {
        return Status{Error::zero_weight};
    }
    if (other.total_ == 0.0) {
        return Status{Error::zero_total};
    }

    Self next = copy();
    const long double factor = weight / other.total_;
    if (!std::isfinite(factor)) {
        return Status{Error::non_finite_float};
    }
    for (const Entry& entry : other.entries_) {
        const Status added = next.add_scaled_entry(entry, factor, AddMode::weight_only);
        if (!added) {
            return added;
        }
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
LongDoubleMassResult OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                      ConvolveInPlaceFn, DisplayFn, KeyHash>::remove_hash(const H& key) {
    const auto slot = index_.find(key);
    if (!slot) {
        return LongDoubleMassResult{Status{}, 0.0};
    }
    const long double mass = entries_[*slot].weight;
    long double new_total = 0.0;
    if (!try_sub_long_double(total_, mass, new_total)) {
        return LongDoubleMassResult{Status{Error::invalid_argument}, 0.0};
    }
    erase_at(*slot);
    total_ = new_total;
    return LongDoubleMassResult{Status{}, mass};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
LongDoubleMassResult OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                      ConvolveInPlaceFn, DisplayFn, KeyHash>::remove_subset(const Self& subset) {
    Self next_odds = copy();
    long double removed = 0.0;
    for (const Entry& entry : subset.entries_) {
        const LongDoubleMassResult one = next_odds.remove_hash(entry.hash);
        if (!one.status) {
            return one;
        }
        long double next = 0.0;
        if (!try_add_long_double(removed, one.mass, next)) {
            return LongDoubleMassResult{Status{Error::non_finite_float}, 0.0L};
        }
        removed = next;
    }
    *this = std::move(next_odds);
    return LongDoubleMassResult{Status{}, removed};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_subset_with_odds(
    const Self& subset, const Self& replacement) {
    Self next = copy();
    const LongDoubleMassResult removed = next.remove_subset(subset);
    if (!removed.status) {
        return removed.status;
    }
    if (removed.mass == 0) {
        return Status{Error::zero_weight};
    }
    const Status added = next.add_odds(replacement, removed.mass);
    if (!added) {
        return added;
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_hash_with_odds(
    const H& key, const Self& replacement) {
    Self next = copy();
    const LongDoubleMassResult removed = next.remove_hash(key);
    if (!removed.status) {
        return removed.status;
    }
    if (removed.mass == 0) {
        return Status{Error::zero_weight};
    }
    const Status added = next.add_odds(replacement, removed.mass);
    if (!added) {
        return added;
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_data_with_odds(
    const D& data, const Self& replacement) {
    return replace_hash_with_odds(hash_function(data), replacement);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_entry_with_odds(
    const Entry& entry, const Self& replacement) {
    return replace_hash_with_odds(entry.hash, replacement);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_subset_with_data(
    const Self& subset, D data) {
    Self next = copy();
    const LongDoubleMassResult removed = next.remove_subset(subset);
    if (!removed.status) {
        return removed.status;
    }
    if (removed.mass == 0) {
        return Status{Error::zero_weight};
    }
    const Status added = next.add(std::move(data), removed.mass);
    if (!added) {
        return added;
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_hash_with_data(const H& key,
                                                                        D data) {
    Self next = copy();
    const LongDoubleMassResult removed = next.remove_hash(key);
    if (!removed.status) {
        return removed.status;
    }
    if (removed.mass == 0) {
        return Status{Error::zero_weight};
    }
    const Status added = next.add(std::move(data), removed.mass);
    if (!added) {
        return added;
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_entry_with_data(
    const Entry& entry, D data) {
    return replace_hash_with_data(entry.hash, std::move(data));
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_data_with_data(
    const D& remove, D replace) {
    return replace_hash_with_data(hash_function(remove), std::move(replace));
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>&
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::reduce() {
    if (total_ == 0.0L || entries_.empty()) {
        return *this;
    }
    long double min_weight = 0.0L;
    long double max_weight = 0.0L;
    for (const Entry& entry : entries_) {
        if (!(entry.weight > 0.0L)) {
            continue;
        }
        if (min_weight == 0.0L || entry.weight < min_weight) {
            min_weight = entry.weight;
        }
        if (entry.weight > max_weight) {
            max_weight = entry.weight;
        }
    }
    long double scale = 1.0L;
    if (!long_double_span_scale(min_weight, max_weight, scale) || scale == 1.0L) {
        return *this;
    }
    Self next = copy();
    long double new_total = 0.0L;
    for (Entry& entry : next.entries_) {
        long double scaled = 0.0L;
        if (!try_mul_long_double(entry.weight, scale, scaled)) {
            return *this;
        }
        entry.weight = scaled;
        new_total += scaled;
    }
    if (!std::isfinite(new_total)) {
        return *this;
    }
    next.total_ = new_total;
    *this = std::move(next);
    return *this;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>&
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::reduce_parallel(unsigned workers) {
    if (total_ == 0.0 || entries_.size() < 2) {
        return reduce();
    }
    workers = resolve_workers(workers, entries_.size());
    if (workers <= 1) {
        return reduce();
    }

    Self saved = copy();
    std::vector<long double> partial_min(workers, 0.0L);
    std::vector<long double> partial_max(workers, 0.0L);
    std::vector<std::thread> threads;
    threads.reserve(workers);
    const std::size_t n = entries_.size();
    for (unsigned w = 0; w < workers; ++w) {
        threads.emplace_back([this, &partial_min, &partial_max, w, workers, n]() {
            long double min_weight = 0.0L;
            long double max_weight = 0.0L;
            for (std::size_t i = w; i < n; i += workers) {
                const long double weight = entries_[i].weight;
                if (!(weight > 0.0L)) {
                    continue;
                }
                if (min_weight == 0.0L || weight < min_weight) {
                    min_weight = weight;
                }
                if (weight > max_weight) {
                    max_weight = weight;
                }
            }
            partial_min[w] = min_weight;
            partial_max[w] = max_weight;
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }

    long double min_weight = 0.0L;
    long double max_weight = 0.0L;
    for (unsigned w = 0; w < workers; ++w) {
        if (partial_min[w] > 0.0L && (min_weight == 0.0L || partial_min[w] < min_weight)) {
            min_weight = partial_min[w];
        }
        if (partial_max[w] > max_weight) {
            max_weight = partial_max[w];
        }
    }
    long double scale = 1.0L;
    if (!long_double_span_scale(min_weight, max_weight, scale) || scale == 1.0L) {
        return *this;
    }

    threads.clear();
    std::vector<long double> partial_total(workers, 0.0L);
    for (unsigned w = 0; w < workers; ++w) {
        threads.emplace_back([this, &partial_total, scale, w, workers, n]() {
            long double local_total = 0.0L;
            for (std::size_t i = w; i < n; i += workers) {
                entries_[i].weight *= scale;
                local_total += entries_[i].weight;
            }
            partial_total[w] = local_total;
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    long double new_total = 0.0L;
    for (long double part : partial_total) {
        new_total += part;
    }
    if (!std::isfinite(new_total)) {
        *this = std::move(saved);
        return reduce();
    }
    for (const Entry& entry : entries_) {
        if (!std::isfinite(entry.weight)) {
            *this = std::move(saved);
            return reduce();
        }
    }
    total_ = new_total;
    return *this;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class... Others>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::merge_with(AddMode mode,
                                                            const Others&... others) {
    Self next = copy();
    Status status{};
    auto merge_one = [&](const Self& other) {
        if (!status) {
            return;
        }
        for (const Entry& entry : other.entries_) {
            status = next.add_hashed(entry.hash, entry.data, entry.weight, mode);
            if (!status) {
                return;
            }
        }
    };
    (merge_one(others), ...);
    if (!status) {
        return status;
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class... Others>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::convolve(const Others&... others) {
    if constexpr (sizeof...(others) == 0) {
        return Status{Error::empty_operands};
    }
    if constexpr (!hook_present_v<ConvolveFn>) {
        return Status{Error::nil_convolve_function};
    } else {
        if (size() == 0 || total_ == 0.0L ||
            ((others.size() == 0 || others.total() == 0.0L) || ...)) {
            return Status{Error::zero_total};
        }
        Self current = copy();
        Status status{};
        auto convolve_one = [&](const Self& other) {
            if (!status) {
                return;
            }

            struct Scratch {
                Entry entry;
                long double weight = 0.0;
                std::size_t scale_index = 0;
            };

            std::vector<Scratch> scratch;
            HashIndex<H, KeyHash> scratch_index{current.key_hash};
            std::vector<long double> local_sums;
            long double running_scale = 1.0;
            Self hook_target = current.as_reference();

            auto product_range_f = [&](std::size_t begin, std::size_t end) {
                long double product = 1.0;
                for (std::size_t i = begin; i < end; ++i) {
                    product *= local_sums[i];
                }
                return product;
            };

            auto bring_to = [&](Scratch& slot, std::size_t scale_index) {
                if (slot.scale_index == scale_index) {
                    return;
                }
                slot.weight *= product_range_f(slot.scale_index, scale_index);
                slot.scale_index = scale_index;
            };

            auto add_scratch = [&](D data, long double weight) {
                H key = current.hash_function(data);
                if (auto found = scratch_index.find(key)) {
                    Scratch& existing = scratch[*found];
                    bring_to(existing, local_sums.size());
                    existing.weight += weight;
                    return;
                }
                Scratch slot;
                slot.entry.hash = key;
                slot.entry.data = std::move(data);
                slot.weight = weight;
                slot.scale_index = local_sums.size();
                scratch_index.insert(key, static_cast<std::uint32_t>(scratch.size()));
                scratch.push_back(std::move(slot));
            };

            for (const Entry& a : current.entries_) {
                for (const Entry& b : other.entries_) {
                    const Entry hook_a = copy_entry_long_double(a, current.copy_function);
                    const Entry hook_b = copy_entry_long_double(b, other.copy_function);
                    const std::vector<Entry> children =
                        current.convolve_function(&hook_target, hook_a, hook_b);
                    long double local_sum = 0.0;
                    for (const Entry& child : children) {
                        local_sum += child.weight;
                    }
                    const bool scale_pair = local_sum > 1.0 + kLongDoubleEpsilon;
                    if (scale_pair) {
                        local_sums.push_back(local_sum);
                    }
                    for (const Entry& child : children) {
                        long double weight = child.weight * a.weight * b.weight * running_scale;
                        add_scratch(child.data, weight);
                    }
                    if (scale_pair) {
                        running_scale *= local_sum;
                    }
                }
            }

            Self next = current.as_reference();
            next.entries_.reserve(scratch.size());
            for (Scratch& slot : scratch) {
                bring_to(slot, local_sums.size());
                if (!std::isfinite(slot.weight)) {
                    status = Status{Error::non_finite_float};
                    return;
                }
                slot.entry.weight = slot.weight;
                const Status added = next.add_entry(slot.entry);
                if (!added) {
                    status = added;
                    return;
                }
            }
            next.reduce();
            current = std::move(next);
        };
        (convolve_one(others), ...);
        if (!status) {
            return status;
        }
        *this = std::move(current);
        return Status{};
    }
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class... Others>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::convolve_in_place(
    const Others&... others) {
    if constexpr (sizeof...(others) == 0) {
        return Status{Error::empty_operands};
    }
    if constexpr (!hook_present_v<ConvolveInPlaceFn>) {
        return Status{Error::nil_convolve_in_place};
    } else {
        if (size() == 0 || total_ == 0.0L ||
            ((others.size() == 0 || others.total() == 0.0L) || ...)) {
            return Status{Error::zero_total};
        }
        Self current = copy();
        Status status{};
        auto convolve_one = [&](const Self& other) {
            if (!status) {
                return;
            }
            std::vector<Entry> left;
            left.reserve(current.entries_.size());
            for (const Entry& entry : current.entries_) {
                left.push_back(copy_entry_long_double(entry, current.copy_function));
            }
            current.clear();
            for (const Entry& a : left) {
                for (const Entry& b : other.entries_) {
                    if (!status) {
                        return;
                    }
                    const Entry hook_a = copy_entry_long_double(a, current.copy_function);
                    const Entry hook_b = copy_entry_long_double(b, other.copy_function);
                    using Result = std::invoke_result_t<ConvolveInPlaceFn&, Self*, const Entry&,
                                                        const Entry&>;
                    if constexpr (std::is_void_v<Result>) {
                        current.convolve_in_place_hook(&current, hook_a, hook_b);
                    } else {
                        status = current.convolve_in_place_hook(&current, hook_a, hook_b);
                    }
                }
            }
        };
        (convolve_one(others), ...);
        if (!status) {
            return status;
        }
        *this = std::move(current);
        return Status{};
    }
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class MapFn>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::extend(MapFn map) {
    Self next = as_reference();
    next.entries_.reserve(entries_.size());
    for (const Entry& entry : entries_) {
        Entry mapped = copy_entry_long_double(entry, copy_function);
        mapped.data = map(mapped);
        mapped.hash = hash_function(mapped.data);
        const Status added = next.add_hashed(mapped.hash, mapped.data, mapped.weight,
                                             AddMode::weight_only);
        if (!added) {
            return added;
        }
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class FanFn>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::extend_odds(FanFn fan, OddsFlags flags) {
    if (entries_.empty()) {
        return Status{};
    }

    Self snapshot = copy();
    std::vector<Self> children;
    children.reserve(snapshot.entries_.size());
    long double product = 1.0;
    for (const Entry& entry : snapshot.entries_) {
        Self child = fan(snapshot, entry);
        if (child.total_ == 0.0) {
            return Status{Error::zero_total};
        }
        product *= child.total_;
        children.push_back(std::move(child));
    }
    if (!std::isfinite(product)) {
        return Status{Error::non_finite_float};
    }

    Self next = as_reference();
    const AddMode mode = mode_from_flags(flags);
    for (std::size_t i = 0; i < snapshot.entries_.size(); ++i) {
        Self child = std::move(children[i]);
        const long double scale_factor = product * snapshot.entries_[i].weight / child.total_;
        const Status scaled = child.scale(scale_factor);
        if (!scaled) {
            return scaled;
        }
        for (const Entry& entry : child.entries_) {
            const Status added =
                next.add_hashed(entry.hash, entry.data, entry.weight, mode);
            if (!added) {
                return added;
            }
        }
    }
    next.reduce();
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class MapFn>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::extend_parallel(MapFn map,
                                                                 unsigned workers) {
    workers = resolve_workers(workers, entries_.size());
    if (workers <= 1) {
        return extend(map);
    }

    std::vector<Entry> mapped;
    mapped.reserve(entries_.size());
    for (const Entry& entry : entries_) {
        mapped.push_back(copy_entry_long_double(entry, copy_function));
    }
    std::vector<std::thread> threads;
    const std::size_t n = mapped.size();
    for (unsigned w = 0; w < workers; ++w) {
        threads.emplace_back([&, w]() {
            for (std::size_t i = w; i < n; i += workers) {
                mapped[i].data = map(mapped[i]);
                mapped[i].hash = hash_function(mapped[i].data);
            }
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }

    Self next = as_reference();
    for (const Entry& entry : mapped) {
        const Status added =
            next.add_hashed(entry.hash, entry.data, entry.weight, AddMode::weight_only);
        if (!added) {
            return added;
        }
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class FanFn>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::extend_odds_parallel(
    FanFn fan, OddsFlags flags, unsigned workers) {
    workers = resolve_workers(workers, entries_.size());
    if (workers <= 1) {
        return extend_odds(fan, flags);
    }

    Self snapshot = copy();
    std::vector<Self> children(snapshot.entries_.size(), as_reference());
    std::vector<Status> statuses(workers, Status{});
    std::vector<std::thread> threads;
    const std::size_t n = snapshot.entries_.size();
    for (unsigned w = 0; w < workers; ++w) {
        threads.emplace_back([&, w]() {
            for (std::size_t i = w; i < n; i += workers) {
                children[i] = fan(snapshot, snapshot.entries_[i]);
                if (children[i].total_ == 0.0) {
                    statuses[w] = Status{Error::zero_total};
                    return;
                }
            }
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    for (const Status& status : statuses) {
        if (!status) {
            return status;
        }
    }

    long double product = 1.0;
    for (const Self& child : children) {
        product *= child.total_;
    }
    if (!std::isfinite(product)) {
        return Status{Error::non_finite_float};
    }

    Self next = as_reference();
    const AddMode mode = mode_from_flags(flags);
    for (std::size_t i = 0; i < n; ++i) {
        const long double scale_factor = product * snapshot.entries_[i].weight / children[i].total_;
        const Status scaled = children[i].scale(scale_factor);
        if (!scaled) {
            return scaled;
        }
        for (const Entry& entry : children[i].entries_) {
            const Status added =
                next.add_hashed(entry.hash, entry.data, entry.weight, mode);
            if (!added) {
                return added;
            }
        }
    }
    next.reduce_parallel(workers);
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class Pred>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>&
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::remove_condition(Pred pred) {
    std::uint32_t i = 0;
    while (i < entries_.size()) {
        if (pred(entries_[i])) {
            total_ -= entries_[i].weight;
            erase_at(i);
        } else {
            ++i;
        }
    }
    return *this;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class... Preds>
std::vector<OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                       ConvolveInPlaceFn, DisplayFn, KeyHash>>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::split_by_conditions(Preds... preds) const {
    std::vector<Self> parts(sizeof...(preds) + 1, as_reference());
    for (const Entry& entry : entries_) {
        std::size_t bucket = sizeof...(preds);
        std::size_t i = 0;
        auto match = [&](auto& pred) {
            if (bucket == sizeof...(preds) && pred(entry)) {
                bucket = i;
            }
            ++i;
        };
        (match(preds), ...);
        if (!parts[bucket].add_entry(entry)) {
            return {};
        }
    }
    return parts;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class Pred>
long double OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                         ConvolveInPlaceFn, DisplayFn, KeyHash>::condition_weight(Pred pred) const {
    long double sum = 0.0;
    for (const Entry& entry : entries_) {
        if (pred(entry)) {
            sum += entry.weight;
        }
    }
    return sum;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class Pred>
bool OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                ConvolveInPlaceFn, DisplayFn, KeyHash>::condition_all_true(Pred pred) const {
    for (const Entry& entry : entries_) {
        if (!pred(entry)) {
            return false;
        }
    }
    return true;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class Pred>
bool OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                ConvolveInPlaceFn, DisplayFn, KeyHash>::condition_all_false(Pred pred) const {
    for (const Entry& entry : entries_) {
        if (pred(entry)) {
            return false;
        }
    }
    return true;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class URBG>
std::optional<typename OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                  ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::sample(URBG& rng) const {
    if (total_ <= 0.0 || entries_.empty() || !std::isfinite(total_)) {
        return std::nullopt;
    }
    std::uniform_real_distribution<long double> dist(0.0, 1.0);
    long double ticket = dist(rng) * total_;
    if (ticket >= total_) {
        ticket = std::nextafter(total_, 0.0);
    }
    for (const Entry& entry : entries_) {
        if (ticket < entry.weight) {
            return copy_entry_long_double(entry, copy_function);
        }
        ticket -= entry.weight;
    }
    return copy_entry_long_double(entries_.back(), copy_function);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
std::optional<typename OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                  ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::sample() const {
    thread_local std::mt19937_64 rng{std::random_device{}()};
    return sample(rng);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
std::string OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                       ConvolveInPlaceFn, DisplayFn, KeyHash>::to_string() const {
    auto ordered = sorted_entries([](const Entry& a, const Entry& b) {
        return sort_weight_asc_long_double(a, b) < 0;
    });
    std::ostringstream out;
    out << "OddsLongDouble{total:" << total_ << " entries:[";
    for (std::size_t i = 0; i < ordered.size(); ++i) {
        if (i != 0) {
            out << ", ";
        }
        out << display_function(ordered[i]->data) << ":" << ordered[i]->weight;
    }
    out << "]}";
    return out.str();
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class Cmp>
std::vector<const typename OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                      ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry*>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::sorted_entries(Cmp cmp) const {
    std::vector<const Entry*> ordered;
    ordered.reserve(entries_.size());
    for (const Entry& entry : entries_) {
        ordered.push_back(&entry);
    }
    std::sort(ordered.begin(), ordered.end(),
              [&](const Entry* a, const Entry* b) { return cmp(*a, *b); });
    return ordered;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
std::optional<typename OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                  ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::min_entry() const {
    if (entries_.empty()) {
        return std::nullopt;
    }
    const Entry* best = &entries_.front();
    for (const Entry& entry : entries_) {
        if (entry.weight < best->weight) {
            best = &entry;
        }
    }
    return copy_entry_long_double(*best, copy_function);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
std::optional<typename OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                  ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::max_entry() const {
    if (entries_.empty()) {
        return std::nullopt;
    }
    const Entry* best = &entries_.front();
    for (const Entry& entry : entries_) {
        if (entry.weight > best->weight) {
            best = &entry;
        }
    }
    return copy_entry_long_double(*best, copy_function);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
long double OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::weight_as_percent(
    long double weight) const {
    if (total_ == 0.0) {
        return 0.0;
    }
    return 100.0 * weight / total_;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::update_hashes() {
    Self next = as_reference();
    for (const Entry& entry : entries_) {
        const H key = hash_function(entry.data);
        const Status added =
            next.add_hashed(key, entry.data, entry.weight, AddMode::weight_only);
        if (!added) {
            return added;
        }
    }
    *this = std::move(next);
    return Status{};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
std::vector<std::pair<H, long double>>
OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::hash_weights() const {
    std::vector<std::pair<H, long double>> out;
    out.reserve(entries_.size());
    for (const Entry& entry : entries_) {
        out.emplace_back(entry.hash, entry.weight);
    }
    return out;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class D2, HashKey H2, class MapFn, class HashFn2>
auto OddsLongDouble<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                ConvolveInPlaceFn, DisplayFn, KeyHash>::translate(MapFn map, HashFn2 hash) const
    -> OddsLongDouble<D2, H2, HashFn2> {
    OddsLongDouble<D2, H2, HashFn2> out{std::move(hash)};
    for (const Entry& entry : entries_) {
        const Entry cloned = copy_entry_long_double(entry, copy_function);
        D2 mapped = map(cloned);
        if (!out.add(std::move(mapped), cloned.weight)) {
            return OddsLongDouble<D2, H2, HashFn2>{std::move(out.hash_function)};
        }
    }
    return out;
}

}  // namespace odds
