#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <string>

namespace {

auto identity_hash = [](const std::string& s) { return s; };
using StringOdds = odds::OddsBigInt<std::string, std::string, decltype(identity_hash)>;

void test_add_entry_and_copy() {
    StringOdds o{identity_hash};
    const auto entry =
        odds::make_entry_bigint<std::string, std::string>("h", "d", odds::BigInt{4});
    expect(o.add_entry(entry).ok(), "add entry");
    expect(o.find("h") != nullptr && o.find("h")->data == "d" && o.total() == odds::BigInt{4},
           "add entry stores payload");

    int calls = 0;
    auto copy = [&calls](const std::string& s) {
        ++calls;
        return s;
    };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), decltype(copy)> copied{
        identity_hash, copy};
    expect(copied.add("v", odds::BigInt{1}).ok() && calls == 1, "insert applies copy hook");
    expect(copied.add_entry(odds::make_entry_bigint<std::string, std::string>("h", "v",
                                                                              odds::BigInt{2}))
                   .ok() &&
               calls == 2,
           "add_entry applies copy hook");
}

void test_combine_paths() {
    auto combine = [](const std::string& a, const std::string& b) { return a + ":" + b; };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     decltype(combine)>
        o{identity_hash, {}, combine};
    expect(o.add_combine("k", odds::BigInt{1}).ok() && o.add_combine("k", odds::BigInt{2}).ok(),
           "combine add");
    expect(o.find("k")->data == "k:k" && o.find("k")->weight == odds::BigInt{3},
           "combine merges data");
    expect(o.add_entry_combine(
               odds::make_entry_bigint<std::string, std::string>("k", "z", odds::BigInt{1}))
               .ok(),
           "entry combine");
    expect(o.find("k")->data == "k:k:z", "entry combine merges");

    StringOdds missing{identity_hash};
    expect(missing.add("k", odds::BigInt{1}).ok(), "setup missing combine");
    const auto status = missing.add_combine("k", odds::BigInt{1});
    expect(status.error == odds::Error::nil_combine_function, "missing combine hook");
    expect(missing.find("k")->weight == odds::BigInt{1}, "missing combine leaves weight");
}

void test_combine_in_place_paths() {
    int calls = 0;
    auto combine_in_place = [&calls](const std::string& a, const std::string&) {
        ++calls;
        return a;
    };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, decltype(combine_in_place)>
        o{identity_hash, {}, {}, combine_in_place};
    expect(o.add_combine_in_place("k", odds::BigInt{1}).ok() &&
               o.add_combine_in_place("k", odds::BigInt{2}).ok(),
           "in-place add");
    expect(calls == 1 && o.find("k")->weight == odds::BigInt{3}, "in-place combine called");
    expect(o.add_entry_combine_in_place(
               odds::make_entry_bigint<std::string, std::string>("k", "q", odds::BigInt{1}))
               .ok(),
           "entry in-place");
    expect(calls == 2 && o.find("k")->weight == odds::BigInt{4}, "entry in-place result");

    StringOdds missing{identity_hash};
    expect(missing.add("k", odds::BigInt{1}).ok(), "setup missing in-place");
    const auto status = missing.add_combine_in_place("k", odds::BigInt{1});
    expect(status.error == odds::Error::nil_combine_in_place, "missing in-place hook");
}

void test_make_and_zero_weight() {
    auto o = odds::make_bigint<std::string, std::string>(identity_hash);
    expect(o.add("zero", odds::BigInt{}).ok(), "bigint add accepts weight 0");
    expect(o.size() == 1 && o.total().is_zero() && o.find("zero")->weight.is_zero(),
           "zero-weight entry is stored");
}

void test_index_grows() {
    StringOdds o{identity_hash};
    for (int i = 0; i < 32; ++i) {
        expect(o.add("k" + std::to_string(i), odds::BigInt{1}).ok(), "growth insert");
    }
    expect(o.size() == 32 && o.total() == odds::BigInt{32}, "index growth keeps all entries");
    expect(o.find("k31") != nullptr, "lookup after growth");
}

}  // namespace

int main() {
    test_add_entry_and_copy();
    test_combine_paths();
    test_combine_in_place_paths();
    test_make_and_zero_weight();
    test_index_grows();
    return finish_tests("bigint add tests");
}
