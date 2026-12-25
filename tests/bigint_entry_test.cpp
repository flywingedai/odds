#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <string>
#include <vector>

namespace {

int identity_int(int v) { return v; }

void test_make_entry_with_hash() {
    const auto entry = odds::make_entry_bigint<std::string, int>(99, "payload", odds::BigInt{42});
    expect(entry.hash == 99 && entry.data == "payload" && entry.weight == odds::BigInt{42},
           "make_entry_bigint with known hash");
}

void test_make_entry_derives_hash() {
    auto hash = identity_int;
    const auto entry = odds::make_entry_bigint<int, int>(hash, 5, odds::BigInt{});
    expect(entry.hash == 5 && entry.data == 5 && entry.weight.is_zero(),
           "make_entry_bigint derives hash from data");
}

void test_copy_independent_weight() {
    const auto original = odds::make_entry_bigint<std::string, int>(1, "x", odds::BigInt{10});
    auto copied = odds::copy_entry_bigint(original);
    copied.weight = odds::BigInt{99};
    expect(original.weight == odds::BigInt{10}, "copied weight is independent");
}

void test_copy_identity_value_data() {
    const auto original = odds::make_entry_bigint<std::vector<int>, int>(0, {1, 2}, odds::BigInt{1});
    auto copied = odds::copy_entry_bigint(original);
    copied.data[0] = 99;
    expect(original.data[0] == 1, "identity copy duplicates vector payload");
}

void test_copy_custom_detaches() {
    struct Payload {
        int n;
    };
    Payload payload{1};
    const auto original = odds::make_entry_bigint<Payload*, int>(1, &payload, odds::BigInt{1});
    auto copy_data = [](Payload* data) { return new Payload{data->n}; };
    auto copied = odds::copy_entry_bigint(original, copy_data);
    copied.data->n = 99;
    expect(original.data->n == 1, "custom copy detaches pointer payload");
    delete copied.data;
}

void test_entry_string_value() {
    const auto entry = odds::make_entry_bigint<std::string, int>(1, "d", odds::BigInt{2});
    expect(odds::entry_bigint_string(entry) == "EntryBigInt{hash:1 data:d weight:2}",
           "entry string format");
}

void test_sort_weights() {
    const auto light = odds::make_entry_bigint<int, int>(1, 0, odds::BigInt{1});
    const auto heavy = odds::make_entry_bigint<int, int>(1, 0, odds::BigInt{2});
    expect(odds::sort_weight_asc_bigint(light, heavy) < 0, "asc orders lighter first");
    expect(odds::sort_weight_desc_bigint(heavy, light) < 0, "desc orders heavier first");
    expect(odds::sort_weight_asc_bigint(light, light) == 0, "asc equal weights");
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
    return finish_tests("bigint entry tests");
}
