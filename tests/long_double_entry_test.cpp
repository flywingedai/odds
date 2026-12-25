#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <string>
#include <vector>

namespace {

int identity_int(int v) { return v; }

void test_make_entry_with_hash() {
    const auto entry = odds::make_entry_long_double<std::string, int>(99, "payload", 4.5L);
    expect(entry.hash == 99 && entry.data == "payload" && entry.weight == 4.5L,
           "make_entry_long_double with known hash");
}

void test_make_entry_derives_hash() {
    auto hash = identity_int;
    const auto entry = odds::make_entry_long_double<int, int>(hash, 5, 0.0L);
    expect(entry.hash == 5 && entry.data == 5 && entry.weight == 0.0L,
           "make_entry_long_double derives hash from data");
}

void test_copy_independent_weight() {
    const auto original = odds::make_entry_long_double<std::string, int>(1, "x", 1.0L);
    auto copied = odds::copy_entry_long_double(original);
    copied.weight = 9.0L;
    expect(original.weight == 1.0L, "copied weight is independent");
}

void test_copy_identity_value_data() {
    const auto original = odds::make_entry_long_double<std::vector<int>, int>(0, {1, 2}, 1.0L);
    auto copied = odds::copy_entry_long_double(original);
    copied.data[0] = 99;
    expect(original.data[0] == 1, "identity copy duplicates vector payload");
}

void test_copy_custom_detaches() {
    struct Payload {
        int n;
    };
    Payload payload{1};
    const auto original = odds::make_entry_long_double<Payload*, int>(1, &payload, 1.0L);
    auto copy_data = [](Payload* data) { return new Payload{data->n}; };
    auto copied = odds::copy_entry_long_double(original, copy_data);
    copied.data->n = 99;
    expect(original.data->n == 1, "custom copy detaches pointer payload");
    delete copied.data;
}

void test_entry_string_value() {
    const auto entry = odds::make_entry_long_double<std::string, int>(1, "d", 2.0L);
    expect(odds::entry_long_double_string(entry) == "EntryLongDouble{hash:1 data:d weight:2}",
           "entry string format");
}

void test_sort_weights() {
    const auto light = odds::make_entry_long_double<int, int>(1, 0, 1.0L);
    const auto heavy = odds::make_entry_long_double<int, int>(1, 0, 2.0L);
    expect(odds::sort_weight_asc_long_double(light, heavy) < 0, "asc orders lighter first");
    expect(odds::sort_weight_desc_long_double(heavy, light) < 0, "desc orders heavier first");
    expect(odds::sort_weight_asc_long_double(light, light) == 0, "asc equal weights");
}

}  // namespace

int main() {
    test_make_entry_with_hash();
    test_make_entry_derives_hash();
    test_copy_independent_weight();
    test_copy_identity_value_data();
    test_copy_custom_detaches();
    test_entry_string_value();
    test_sort_weights();
    return finish_tests("long double entry tests");
}
