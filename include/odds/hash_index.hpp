#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace odds {

/// Key type usable in the hash index: equality-comparable.
template <class H>
concept HashKey = std::equality_comparable<H>;

/// True when `H` can be hashed with `std::hash<H>`.
template <class H>
concept StdHashable = requires(const H& key) {
    { std::hash<H>{}(key) } -> std::convertible_to<std::size_t>;
};

/// True when `KeyHash` can hash a key of type `H`.
template <class KeyHash, class H>
concept KeyHasher = requires(const KeyHash& hasher, const H& key) {
    { hasher(key) } -> std::convertible_to<std::size_t>;
};

/// Default key hasher. Requires `std::hash<H>`; otherwise supply a custom hasher.
template <class H>
struct DefaultKeyHash {
    static_assert(StdHashable<H>,
                  "H must be std::hash-able, or Odds must be given a custom KeyHash");

    std::size_t operator()(const H& key) const { return std::hash<H>{}(key); }
};

/// Open-addressed map from key `H` to a dense entry index.
///
/// Implementation detail of the header-only backends. User code looks up
/// outcomes with `find`, `exists_hash`, and `exists_data` on the distribution.
template <class H, class KeyHash = DefaultKeyHash<H>>
    requires HashKey<H> && KeyHasher<KeyHash, H>
class HashIndex {
public:
    HashIndex() = default;
    explicit HashIndex(KeyHash hasher) : hasher_(std::move(hasher)) {}

    /// Hasher used for bucket placement.
    const KeyHash& hasher() const { return hasher_; }

    /// Return the stored index for `key`, or empty if absent.
    std::optional<std::uint32_t> find(const H& key) const {
        const auto slot = find_slot(key);
        if (!slot) {
            return std::nullopt;
        }
        return slots_[*slot].entry_index;
    }

    /// Insert `key` -> `entry_index`. `key` must not already be present.
    void insert(H key, std::uint32_t entry_index) {
        if (slots_.empty() || (size_ + 1) * 10 >= slots_.size() * 7) {
            grow();
        }
        insert_unchecked(std::move(key), entry_index);
    }

    /// Remove `key` and return its former entry index.
    std::optional<std::uint32_t> erase(const H& key) {
        const auto slot = find_slot(key);
        if (!slot) {
            return std::nullopt;
        }
        const std::uint32_t entry_index = slots_[*slot].entry_index;
        erase_slot(*slot);
        return entry_index;
    }

    /// Update the stored index for an existing `key`.
    void set_index(const H& key, std::uint32_t entry_index) {
        const auto slot = find_slot(key);
        if (slot) {
            slots_[*slot].entry_index = entry_index;
        }
    }

    /// Drop every key. The hasher stays in place.
    void clear() {
        slots_.clear();
        size_ = 0;
    }

    /// Number of occupied keys.
    std::size_t size() const { return size_; }

private:
    struct Slot {
        std::optional<H> key;
        std::uint32_t entry_index = 0;
    };

    std::optional<std::size_t> find_slot(const H& key) const {
        if (slots_.empty()) {
            return std::nullopt;
        }
        std::size_t slot = bucket(key);
        for (;;) {
            const Slot& current = slots_[slot];
            if (!current.key) {
                return std::nullopt;
            }
            if (*current.key == key) {
                return slot;
            }
            slot = (slot + 1) & (slots_.size() - 1);
        }
    }

    std::size_t bucket(const H& key) const {
        return hasher_(key) & (slots_.size() - 1);
    }

    void insert_unchecked(H key, std::uint32_t entry_index) {
        std::size_t slot = bucket(key);
        while (slots_[slot].key) {
            slot = (slot + 1) & (slots_.size() - 1);
        }
        slots_[slot].key = std::move(key);
        slots_[slot].entry_index = entry_index;
        ++size_;
    }

    void erase_slot(std::size_t slot) {
        const std::size_t mask = slots_.size() - 1;
        slots_[slot].key.reset();
        --size_;

        std::size_t next = (slot + 1) & mask;
        while (slots_[next].key) {
            const std::size_t home = bucket(*slots_[next].key);
            const bool wrapped = next < slot;
            const bool home_outside = wrapped ? (home <= slot && home > next)
                                              : (home <= slot || home > next);
            if (home_outside) {
                slots_[slot] = std::move(slots_[next]);
                slots_[next].key.reset();
                slot = next;
            }
            next = (next + 1) & mask;
        }
    }

    void grow() {
        std::vector<Slot> old = std::move(slots_);
        const std::size_t next = old.empty() ? 8 : old.size() * 2;
        slots_.assign(next, Slot{});
        size_ = 0;
        for (Slot& slot : old) {
            if (slot.key) {
                insert_unchecked(std::move(*slot.key), slot.entry_index);
            }
        }
    }

    KeyHash hasher_{};
    std::vector<Slot> slots_;
    std::size_t size_ = 0;
};

}  // namespace odds
