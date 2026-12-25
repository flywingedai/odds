#include "odds/hash_index.hpp"
#include "uint64_test_support.hpp"

#include <cstddef>
#include <optional>

namespace {

struct LowHash {
    std::size_t operator()(int key) const { return static_cast<std::size_t>(key); }
};

void test_insert_find_missing() {
    odds::HashIndex<int, LowHash> index{LowHash{}};
    expect(index.size() == 0 && !index.find(1).has_value(), "empty index");
    index.insert(1, 10);
    const auto found = index.find(1);
    expect(found.has_value() && *found == 10 && index.size() == 1, "insert then find");
    expect(!index.find(2).has_value(), "missing key");
    expect(index.hasher()(3) == 3, "stored hasher");
}

void test_grow_keeps_keys() {
    odds::HashIndex<int, LowHash> index{LowHash{}};
    for (int i = 0; i < 32; ++i) {
        index.insert(i, static_cast<std::uint32_t>(i + 100));
    }
    expect(index.size() == 32, "grow keeps size");
    for (int i = 0; i < 32; ++i) {
        const auto found = index.find(i);
        expect(found.has_value() && *found == static_cast<std::uint32_t>(i + 100),
               "lookup after grow");
    }
}

void test_erase_and_set_index() {
    odds::HashIndex<int, LowHash> index{LowHash{}};
    index.insert(1, 1);
    index.insert(2, 2);
    index.set_index(2, 20);
    expect(index.find(2).has_value() && *index.find(2) == 20, "set_index updates");
    index.set_index(9, 1);
    expect(!index.find(9).has_value(), "set_index missing is a no-op");

    const auto erased = index.erase(1);
    expect(erased.has_value() && *erased == 1 && !index.find(1).has_value(), "erase present");
    expect(index.size() == 1 && index.find(2).has_value(), "erase leaves other keys");
    expect(!index.erase(1).has_value(), "erase missing");
}

void test_erase_wraps_probe_chain() {
    odds::HashIndex<int, LowHash> index{LowHash{}};
    // First grow uses 8 slots. Keys 7, 15, and 23 land on the last bucket and wrap.
    index.insert(7, 7);
    index.insert(15, 15);
    index.insert(23, 23);
    index.insert(6, 6);
    expect(index.find(7) && *index.find(7) == 7, "wrap chain home");
    expect(index.find(15) && *index.find(15) == 15, "wrap chain next");
    expect(index.find(23) && *index.find(23) == 23, "wrap chain wrapped");

    const auto erased = index.erase(7);
    expect(erased.has_value() && *erased == 7, "erase wrap-chain head");
    expect(index.find(15) && *index.find(15) == 15, "wrapped successor still found");
    expect(index.find(23) && *index.find(23) == 23, "second wrapped successor still found");
    expect(index.find(6) && *index.find(6) == 6, "unrelated key still found");

    expect(index.erase(15).has_value(), "erase middle of wrapped chain");
    expect(index.find(23) && *index.find(23) == 23, "tail survives middle erase");
}

void test_clear() {
    odds::HashIndex<int, LowHash> index{LowHash{}};
    index.insert(1, 1);
    index.insert(2, 2);
    index.clear();
    expect(index.size() == 0 && !index.find(1).has_value() && !index.find(2).has_value(),
           "clear drops keys");
    index.insert(3, 3);
    expect(index.find(3).has_value() && *index.find(3) == 3, "insert after clear");
}

}  // namespace

int main() {
    test_insert_find_missing();
    test_grow_keeps_keys();
    test_erase_and_set_index();
    test_erase_wraps_probe_chain();
    test_clear();
    return finish_tests("hash index tests");
}
