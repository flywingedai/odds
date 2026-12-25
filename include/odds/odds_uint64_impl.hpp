#pragma once

#include "odds/odds_uint64.hpp"

#include <type_traits>

namespace odds {

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
AddMode OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
unsigned OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::add_hashed(H key, D incoming,
                                                            std::uint64_t weight,
                                                            AddMode mode) {
    if (auto slot = index_.find(key)) {
        return collide(*slot, std::move(incoming), weight, mode);
    }
    return insert(std::move(key), std::move(incoming), weight);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::insert(H key, D incoming,
                                                        std::uint64_t weight) {
    std::uint64_t new_total = 0;
    if (!try_add_uint64(total_, weight, new_total)) {
        return Status{Error::uint64_overflow};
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::collide(std::uint32_t entry_index,
                                                         D incoming,
                                                         std::uint64_t weight,
                                                         AddMode mode) {
    Entry& existing = entries_[entry_index];

    if (mode == AddMode::combine_in_place && !hook_present_v<CombineInPlaceFn>) {
        return Status{Error::nil_combine_in_place};
    }
    if (mode == AddMode::combine && !hook_present_v<CombineFn>) {
        return Status{Error::nil_combine_function};
    }

    std::uint64_t new_weight = 0;
    std::uint64_t new_total = 0;
    if (!try_add_uint64(existing.weight, weight, new_weight) ||
        !try_add_uint64(total_, weight, new_total)) {
        return Status{Error::uint64_overflow};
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
void OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
void OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                ConvolveInPlaceFn, DisplayFn, KeyHash>::rebuild_index() {
    index_.clear();
    for (std::uint32_t i = 0; i < entries_.size(); ++i) {
        index_.insert(entries_[i].hash, i);
    }
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::add_scaled_entry(const Entry& entry,
                                                                  std::uint64_t factor,
                                                                  AddMode mode) {
    std::uint64_t scaled = 0;
    if (!try_mul_uint64(entry.weight, factor, scaled)) {
        return Status{Error::uint64_overflow};
    }
    return add_hashed(entry.hash, entry.data, scaled, mode);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::scale(std::uint64_t factor) {
    if (factor == 0) {
        clear();
        return Status{};
    }
    if (factor == 1 || entries_.empty()) {
        return Status{};
    }

    std::uint64_t new_total = 0;
    if (!try_mul_uint64(total_, factor, new_total)) {
        return Status{Error::uint64_overflow};
    }
    for (const Entry& entry : entries_) {
        std::uint64_t scaled = 0;
        if (!try_mul_uint64(entry.weight, factor, scaled)) {
            return Status{Error::uint64_overflow};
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::add_odds(const Self& other,
                                                          std::uint64_t weight) {
    if (weight == 0) {
        return Status{Error::zero_weight};
    }
    if (other.total_ == 0) {
        return Status{Error::zero_total};
    }

    Self next = copy();
    const std::uint64_t g = gcd_uint64(other.total_, weight);
    const Status scaled = next.scale(other.total_ / g);
    if (!scaled) {
        return scaled;
    }
    const std::uint64_t factor = weight / g;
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
MassResult OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                      ConvolveInPlaceFn, DisplayFn, KeyHash>::remove_hash(const H& key) {
    const auto slot = index_.find(key);
    if (!slot) {
        return MassResult{Status{}, 0};
    }
    const std::uint64_t mass = entries_[*slot].weight;
    std::uint64_t new_total = 0;
    if (!try_sub_uint64(total_, mass, new_total)) {
        return MassResult{Status{Error::invalid_argument}, 0};
    }
    erase_at(*slot);
    total_ = new_total;
    return MassResult{Status{}, mass};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
MassResult OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                      ConvolveInPlaceFn, DisplayFn, KeyHash>::remove_subset(const Self& subset) {
    Self next_odds = copy();
    std::uint64_t removed = 0;
    for (const Entry& entry : subset.entries_) {
        const MassResult one = next_odds.remove_hash(entry.hash);
        if (!one.status) {
            return one;
        }
        std::uint64_t next = 0;
        if (!try_add_uint64(removed, one.mass, next)) {
            return MassResult{Status{Error::uint64_overflow}, 0};
        }
        removed = next;
    }
    *this = std::move(next_odds);
    return MassResult{Status{}, removed};
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_subset_with_odds(
    const Self& subset, const Self& replacement) {
    Self next = copy();
    const MassResult removed = next.remove_subset(subset);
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_hash_with_odds(
    const H& key, const Self& replacement) {
    Self next = copy();
    const MassResult removed = next.remove_hash(key);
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_data_with_odds(
    const D& data, const Self& replacement) {
    return replace_hash_with_odds(hash_function(data), replacement);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_entry_with_odds(
    const Entry& entry, const Self& replacement) {
    return replace_hash_with_odds(entry.hash, replacement);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_subset_with_data(
    const Self& subset, D data) {
    Self next = copy();
    const MassResult removed = next.remove_subset(subset);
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_hash_with_data(const H& key,
                                                                        D data) {
    Self next = copy();
    const MassResult removed = next.remove_hash(key);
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_entry_with_data(
    const Entry& entry, D data) {
    return replace_hash_with_data(entry.hash, std::move(data));
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::replace_data_with_data(
    const D& remove, D replace) {
    return replace_hash_with_data(hash_function(remove), std::move(replace));
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>&
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::reduce() {
    if (total_ == 0 || entries_.empty()) {
        return *this;
    }
    std::uint64_t g = 0;
    for (const Entry& entry : entries_) {
        g = gcd_uint64(g, entry.weight);
        if (g == 1) {
            return *this;
        }
    }
    if (g <= 1) {
        return *this;
    }
    for (Entry& entry : entries_) {
        entry.weight /= g;
    }
    total_ /= g;
    return *this;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>&
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::reduce_parallel(unsigned workers) {
    if (total_ == 0 || entries_.size() < 2) {
        return reduce();
    }
    workers = resolve_workers(workers, entries_.size());
    if (workers <= 1) {
        return reduce();
    }

    std::vector<std::uint64_t> partial(workers, 0);
    std::vector<std::thread> threads;
    threads.reserve(workers);
    const std::size_t n = entries_.size();
    for (unsigned w = 0; w < workers; ++w) {
        threads.emplace_back([this, &partial, w, workers, n]() {
            std::uint64_t g = 0;
            for (std::size_t i = w; i < n; i += workers) {
                g = gcd_uint64(g, entries_[i].weight);
            }
            partial[w] = g;
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }

    std::uint64_t g = 0;
    for (std::uint64_t part : partial) {
        g = gcd_uint64(g, part);
    }
    if (g <= 1) {
        return *this;
    }

    threads.clear();
    for (unsigned w = 0; w < workers; ++w) {
        threads.emplace_back([this, g, w, workers, n]() {
            for (std::size_t i = w; i < n; i += workers) {
                entries_[i].weight /= g;
            }
        });
    }
    for (std::thread& thread : threads) {
        thread.join();
    }
    total_ /= g;
    return *this;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class... Others>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::convolve(const Others&... others) {
    if constexpr (sizeof...(others) == 0) {
        return Status{Error::empty_operands};
    }
    if constexpr (!hook_present_v<ConvolveFn>) {
        return Status{Error::nil_convolve_function};
    } else {
        if (size() == 0 || total_ == 0 ||
            ((others.size() == 0 || others.total() == 0) || ...)) {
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
                BigInt weight;
                std::size_t scale_index = 0;
            };

            std::vector<Scratch> scratch;
            HashIndex<H, KeyHash> scratch_index{current.key_hash};
            std::vector<BigInt> local_sums;
            BigInt running_scale{1};
            Self hook_target = current.as_reference();

            auto bring_to = [&](Scratch& slot, std::size_t scale_index) {
                if (slot.scale_index == scale_index) {
                    return;
                }
                slot.weight =
                    multiply(slot.weight, product_range(local_sums, slot.scale_index, scale_index));
                slot.scale_index = scale_index;
            };

            auto add_scratch = [&](D data, BigInt weight) {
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
                slot.weight = std::move(weight);
                slot.scale_index = local_sums.size();
                scratch_index.insert(key, static_cast<std::uint32_t>(scratch.size()));
                scratch.push_back(std::move(slot));
            };

            for (const Entry& a : current.entries_) {
                for (const Entry& b : other.entries_) {
                    const Entry hook_a = copy_entry_uint64(a, current.copy_function);
                    const Entry hook_b = copy_entry_uint64(b, other.copy_function);
                    const std::vector<Entry> children =
                        current.convolve_function(&hook_target, hook_a, hook_b);
                    BigInt local_sum;
                    for (const Entry& child : children) {
                        local_sum += BigInt{child.weight};
                    }
                    // Scale existing mass before adding this pair's children.
                    const bool scale_pair = !local_sum.is_zero() && !local_sum.is_one();
                    if (scale_pair) {
                        local_sums.push_back(local_sum);
                    }
                    for (const Entry& child : children) {
                        BigInt weight{child.weight};
                        weight *= a.weight;
                        weight *= b.weight;
                        weight = multiply(weight, running_scale);
                        add_scratch(child.data, std::move(weight));
                    }
                    if (scale_pair) {
                        running_scale = multiply(running_scale, local_sum);
                    }
                }
            }

            Self next = current.as_reference();
            next.entries_.reserve(scratch.size());
            BigInt gcd;
            bool have_gcd = false;
            for (Scratch& slot : scratch) {
                bring_to(slot, local_sums.size());
                if (!have_gcd) {
                    gcd = slot.weight;
                    have_gcd = true;
                } else {
                    gcd = gcd_bigint(gcd, slot.weight);
                }
            }
            if (have_gcd && !gcd.is_zero() && !gcd.is_one()) {
                for (Scratch& slot : scratch) {
                    slot.weight = slot.weight / gcd;
                }
            }
            for (Scratch& slot : scratch) {
                std::uint64_t weight = 0;
                if (!slot.weight.to_uint64(weight)) {
                    status = Status{Error::uint64_overflow};
                    return;
                }
                slot.entry.weight = weight;
                const Status added = next.add_entry(slot.entry);
                if (!added) {
                    status = added;
                    return;
                }
            }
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::convolve_in_place(
    const Others&... others) {
    if constexpr (sizeof...(others) == 0) {
        return Status{Error::empty_operands};
    }
    if constexpr (!hook_present_v<ConvolveInPlaceFn>) {
        return Status{Error::nil_convolve_in_place};
    } else {
        if (size() == 0 || total_ == 0 ||
            ((others.size() == 0 || others.total() == 0) || ...)) {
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
                left.push_back(copy_entry_uint64(entry, current.copy_function));
            }
            current.clear();
            for (const Entry& a : left) {
                for (const Entry& b : other.entries_) {
                    if (!status) {
                        return;
                    }
                    const Entry hook_a = copy_entry_uint64(a, current.copy_function);
                    const Entry hook_b = copy_entry_uint64(b, other.copy_function);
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::extend(MapFn map) {
    Self next = as_reference();
    next.entries_.reserve(entries_.size());
    for (const Entry& entry : entries_) {
        Entry mapped = copy_entry_uint64(entry, copy_function);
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::extend_odds(FanFn fan, OddsFlags flags) {
    if (entries_.empty()) {
        return Status{};
    }

    Self snapshot = copy();
    std::vector<Self> children;
    children.reserve(snapshot.entries_.size());
    BigInt product{1};
    for (const Entry& entry : snapshot.entries_) {
        Self child = fan(snapshot, entry);
        if (child.total_ == 0) {
            return Status{Error::zero_total};
        }
        product *= child.total_;
        children.push_back(std::move(child));
    }

    Self next = as_reference();
    const AddMode mode = mode_from_flags(flags);
    for (std::size_t i = 0; i < snapshot.entries_.size(); ++i) {
        Self child = std::move(children[i]);
        const BigInt numer = multiply(product, BigInt{snapshot.entries_[i].weight});
        const BigInt scale = numer / BigInt{child.total_};
        std::uint64_t scale_factor = 0;
        if (!scale.to_uint64(scale_factor)) {
            return Status{Error::uint64_overflow};
        }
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::extend_parallel(MapFn map,
                                                                 unsigned workers) {
    workers = resolve_workers(workers, entries_.size());
    if (workers <= 1) {
        return extend(map);
    }

    std::vector<Entry> mapped;
    mapped.reserve(entries_.size());
    for (const Entry& entry : entries_) {
        mapped.push_back(copy_entry_uint64(entry, copy_function));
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
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
                if (children[i].total_ == 0) {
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

    BigInt product{1};
    for (const Self& child : children) {
        product *= child.total_;
    }

    Self next = as_reference();
    const AddMode mode = mode_from_flags(flags);
    for (std::size_t i = 0; i < n; ++i) {
        const BigInt numer = multiply(product, BigInt{snapshot.entries_[i].weight});
        const BigInt scale = numer / BigInt{children[i].total_};
        std::uint64_t scale_factor = 0;
        if (!scale.to_uint64(scale_factor)) {
            return Status{Error::uint64_overflow};
        }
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
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>&
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
std::vector<OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                       ConvolveInPlaceFn, DisplayFn, KeyHash>>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
        const Status added = parts[bucket].add_entry(entry);
        if (!added) {
            return {};
        }
    }
    return parts;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class Pred>
std::uint64_t OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                         ConvolveInPlaceFn, DisplayFn, KeyHash>::condition_weight(Pred pred) const {
    std::uint64_t sum = 0;
    for (const Entry& entry : entries_) {
        if (pred(entry)) {
            std::uint64_t next = 0;
            if (!try_add_uint64(sum, entry.weight, next)) {
                return std::numeric_limits<std::uint64_t>::max();
            }
            sum = next;
        }
    }
    return sum;
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
template <class Pred>
bool OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
bool OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
std::optional<typename OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                  ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::sample(URBG& rng) const {
    if (total_ == 0 || entries_.empty()) {
        return std::nullopt;
    }
    std::uniform_int_distribution<std::uint64_t> dist(0, total_ - 1);
    std::uint64_t ticket = dist(rng);
    for (const Entry& entry : entries_) {
        if (ticket < entry.weight) {
            return copy_entry_uint64(entry, copy_function);
        }
        ticket -= entry.weight;
    }
    return copy_entry_uint64(entries_.back(), copy_function);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
std::optional<typename OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                  ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::sample() const {
    thread_local std::mt19937_64 rng{std::random_device{}()};
    return sample(rng);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
std::string OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                       ConvolveInPlaceFn, DisplayFn, KeyHash>::to_string() const {
    auto ordered = sorted_entries([](const Entry& a, const Entry& b) {
        return sort_weight_asc_uint64(a, b) < 0;
    });
    std::ostringstream out;
    out << "OddsUint64{total:" << total_ << " entries:[";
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
std::vector<const typename OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                      ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry*>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
std::optional<typename OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                  ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
    return copy_entry_uint64(*best, copy_function);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
std::optional<typename OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn,
                                  ConvolveFn, ConvolveInPlaceFn, DisplayFn, KeyHash>::Entry>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
    return copy_entry_uint64(*best, copy_function);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
double OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                  ConvolveInPlaceFn, DisplayFn, KeyHash>::weight_as_percent(
    std::uint64_t weight) const {
    if (total_ == 0) {
        return 0.0;
    }
    return 100.0 * static_cast<double>(weight) / static_cast<double>(total_);
}

template <class D, HashKey H, class HashFn, class CopyFn, class CombineFn,
          class CombineInPlaceFn, class ConvolveFn, class ConvolveInPlaceFn,
          class DisplayFn, class KeyHash>
Status OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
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
std::vector<std::pair<H, std::uint64_t>>
OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
           ConvolveInPlaceFn, DisplayFn, KeyHash>::hash_weights() const {
    std::vector<std::pair<H, std::uint64_t>> out;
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
auto OddsUint64<D, H, HashFn, CopyFn, CombineFn, CombineInPlaceFn, ConvolveFn,
                ConvolveInPlaceFn, DisplayFn, KeyHash>::translate(MapFn map, HashFn2 hash) const
    -> OddsUint64<D2, H2, HashFn2> {
    OddsUint64<D2, H2, HashFn2> out{std::move(hash)};
    for (const Entry& entry : entries_) {
        const Entry cloned = copy_entry_uint64(entry, copy_function);
        D2 mapped = map(cloned);
        if (!out.add(std::move(mapped), cloned.weight)) {
            return OddsUint64<D2, H2, HashFn2>{std::move(out.hash_function)};
        }
    }
    return out;
}

}  // namespace odds
