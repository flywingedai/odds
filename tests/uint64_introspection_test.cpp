#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <cstdint>
#include <set>

namespace {

using IntOdds = odds::OddsUint64<int, int, odds::IdentityHash>;
using IntEntry = odds::EntryUint64<int, int>;

IntOdds identity_odds() { return IntOdds{odds::IdentityHash{}}; }

void test_entries_collect() {
    auto o = identity_odds();
    expect(o.add(100, 1).ok() && o.add(200, 2).ok(), "setup entries collect");
    std::set<int> seen;
    for (const auto& entry : o.entries()) {
        seen.insert(entry.data);
    }
    expect(seen.count(100) == 1 && seen.count(200) == 1, "entries visits every payload");
}

void test_entries_early_stop() {
    auto o = identity_odds();
    expect(o.add(1, 1).ok() && o.add(2, 1).ok(), "setup early stop");
    int n = 0;
    for (const auto& entry : o.entries()) {
        (void)entry;
        ++n;
        break;
    }
    expect(n == 1, "entries iteration can stop early");
}

void test_sorted_empty() {
    auto o = identity_odds();
    const auto ordered = o.sorted_entries([](const IntEntry& a, const IntEntry& b) {
        return odds::sort_weight_asc_uint64(a, b) < 0;
    });
    expect(ordered.empty(), "sorted entries empty");
}

void test_sorted_early_stop() {
    auto o = identity_odds();
    expect(o.add(2, 2).ok() && o.add(1, 1).ok(), "setup sorted early stop");
    const auto ordered = o.sorted_entries([](const IntEntry& a, const IntEntry& b) {
        return odds::sort_weight_asc_uint64(a, b) < 0;
    });
    expect(!ordered.empty() && ordered.front()->weight == 1, "sorted early first is lightest");
}

void test_exists_and_first() {
    auto o = identity_odds();
    expect(!o.exists_data(42) && !o.exists_hash(1), "empty exists is false");
    expect(!o.first().has_value(), "first on empty is nullopt");
    expect(o.add(100, 1).ok(), "setup exists");
    expect(o.exists_hash(100) && o.exists_data(100), "exists after insert");
    expect(!o.exists_hash(2) && !o.exists_data(2), "missing keys are absent");
    expect(o.first() == 100, "first returns stored payload");
}

void test_first_without_default_ctor() {
    struct Payload {
        int value;
        explicit Payload(int v) : value(v) {}
    };
    auto hash = [](const Payload& p) { return p.value; };
    using PayloadOdds = odds::OddsUint64<Payload, int, decltype(hash)>;
    PayloadOdds o{hash};
    expect(!o.first().has_value(), "empty first without default ctor");
    expect(o.add(Payload{7}, 1).ok(), "seed first without default ctor");
    const auto got = o.first();
    expect(got.has_value() && got->value == 7, "first without default ctor");
}

void test_sort_weight_desc_pairs() {
    const auto light = odds::make_entry_uint64<int, int>(1, 0, 1);
    const auto heavy = odds::make_entry_uint64<int, int>(1, 0, 2);
    const auto five = odds::make_entry_uint64<int, int>(1, 0, 5);
    const auto three = odds::make_entry_uint64<int, int>(2, 0, 3);
    expect(odds::sort_weight_desc_uint64(heavy, light) < 0, "desc orders heavier first");
    expect(odds::sort_weight_desc_uint64(five, three) < 0, "desc 5 before 3");
}

void test_sorted_weight_asc_desc() {
    auto o = identity_odds();
    expect(o.add(1, 10).ok() && o.add(2, 3).ok() && o.add(3, 7).ok(), "setup sorted weights");
    const auto asc = o.sorted_entries([](const IntEntry& a, const IntEntry& b) {
        return odds::sort_weight_asc_uint64(a, b) < 0;
    });
    expect(asc.size() == 3 && asc[0]->weight == 3 && asc[1]->weight == 7 && asc[2]->weight == 10,
           "ascending weight order");
    const auto desc = o.sorted_entries([](const IntEntry& a, const IntEntry& b) {
        return odds::sort_weight_desc_uint64(a, b) < 0;
    });
    expect(desc.size() == 3 && desc[0]->weight == 10 && desc[2]->weight == 3,
           "descending weight order");
}

void test_sorted_equal_weights() {
    auto o = identity_odds();
    expect(o.add(11, 5).ok() && o.add(22, 5).ok() && o.add(33, 5).ok(), "setup equal weights");
    const auto ordered = o.sorted_entries([](const IntEntry& a, const IntEntry& b) {
        return odds::sort_weight_asc_uint64(a, b) < 0;
    });
    expect(ordered.size() == 3, "equal-weight sort keeps all entries");
    for (const auto* entry : ordered) {
        expect(entry->weight == 5, "equal-weight sort preserves masses");
    }
}

void test_sorted_custom_hash_cmp() {
    auto o = identity_odds();
    expect(o.add(30, 1).ok() && o.add(10, 1).ok(), "setup hash sort");
    const auto ordered = o.sorted_entries(
        [](const IntEntry& a, const IntEntry& b) { return a.hash < b.hash; });
    expect(ordered.size() == 2 && ordered[0]->hash == 10 && ordered[1]->hash == 30,
           "custom hash comparator");
}

void test_sort_equal_weights() {
    const auto a = odds::make_entry_uint64<int, int>(1, 0, 7);
    const auto b = odds::make_entry_uint64<int, int>(2, 0, 7);
    expect(odds::sort_weight_asc_uint64(a, b) == 0, "asc equal weights");
    expect(odds::sort_weight_desc_uint64(a, b) == 0, "desc equal weights");
}

void test_flags() {
    expect(static_cast<std::uint64_t>(odds::OddsFlags::add_default) == 0, "add_default is 0");
    expect(odds::OddsFlags::add_combine != odds::OddsFlags::add_combine_in_place,
           "combine flags differ");
    expect(odds::OddsFlags::convolve_in_place != odds::OddsFlags::add_default,
           "convolve flag is non-zero");
    const auto flags = odds::OddsFlags::add_combine | odds::OddsFlags::convolve_in_place;
    expect(odds::has_flag(flags, odds::OddsFlags::add_combine), "has combine");
    expect(odds::has_flag(flags, odds::OddsFlags::convolve_in_place), "has convolve");
    expect(!odds::has_flag(flags, odds::OddsFlags::add_combine_in_place), "missing in-place bit");
}

}  // namespace

int main() {
    test_entries_collect();
    test_entries_early_stop();
    test_sorted_empty();
    test_sorted_early_stop();
    test_exists_and_first();
    test_first_without_default_ctor();
    test_sort_weight_desc_pairs();
    test_sorted_weight_asc_desc();
    test_sorted_equal_weights();
    test_sorted_custom_hash_cmp();
    test_sort_equal_weights();
    test_flags();
    return finish_tests("uint64 introspection tests");
}
