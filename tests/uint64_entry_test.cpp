#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <string>
#include <vector>

namespace {

int identity_int(int v) { return v; }

void test_make_entry_with_hash() {
    const auto entry = odds::make_entry_uint64<std::string, int>(99, "payload", 42);
    expect(entry.hash == 99 && entry.data == "payload" && entry.weight == 42,
           "make_entry_uint64 with known hash");
}

void test_make_entry_derives_hash() {
    auto hash = identity_int;
    const auto entry = odds::make_entry_uint64<int, int>(hash, 5, 0);
    expect(entry.hash == 5 && entry.data == 5 && entry.weight == 0,
           "make_entry_uint64 derives hash from data");
}

void test_copy_independent_weight() {
    const auto original = odds::make_entry_uint64<std::string, int>(1, "x", 10);
    auto copied = odds::copy_entry_uint64(original);
    copied.weight = 99;
    expect(original.weight == 10, "copied weight is independent");
}

void test_copy_identity_value_data() {
    const auto original = odds::make_entry_uint64<std::vector<int>, int>(0, {1, 2}, 1);
    auto copied = odds::copy_entry_uint64(original);
    copied.data[0] = 99;
    expect(original.data[0] == 1, "identity copy duplicates vector payload");
}

void test_copy_custom_detaches() {
    struct Payload {
        int n;
    };
    Payload payload{1};
    const auto original = odds::make_entry_uint64<Payload*, int>(1, &payload, 1);
    auto copy_data = [](Payload* data) { return new Payload{data->n}; };
    auto copied = odds::copy_entry_uint64(original, copy_data);
    copied.data->n = 99;
    expect(original.data->n == 1, "custom copy detaches pointer payload");
    delete copied.data;
}

void test_entry_string_value() {
    const auto entry = odds::make_entry_uint64<std::string, int>(1, "d", 2);
    expect(odds::entry_uint64_string(entry) == "EntryUint64{hash:1 data:d weight:2}",
           "entry string format");
}

}  // namespace

int main() {
    test_make_entry_with_hash();
    test_make_entry_derives_hash();
    test_copy_independent_weight();
    test_copy_identity_value_data();
    test_copy_custom_detaches();
    test_entry_string_value();
    return finish_tests("uint64 entry tests");
}
