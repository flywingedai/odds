#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <string>

namespace {

auto identity_hash = [](const std::string& s) { return s; };

using StringOdds = odds::OddsBigInt<std::string, std::string, decltype(identity_hash)>;

odds::BigInt sum_weights(const StringOdds& o) {
    odds::BigInt sum;
    for (const auto& entry : o.entries()) {
        sum += entry.weight;
    }
    return sum;
}

void test_add_and_reduce() {
    StringOdds o{identity_hash};
    expect(o.add("a", odds::BigInt{4}).ok(), "bigint add succeeds");
    expect(o.add("a", odds::BigInt{2}).ok(), "bigint collision add");
    expect(o.total() == odds::BigInt{6} && sum_weights(o) == o.total(), "bigint total invariant");
    expect(o.add("b", odds::BigInt{4}).ok(), "second key");
    o.reduce();
    expect(o.total() == odds::BigInt{5}, "gcd reduce divides total");
    const auto* a = o.find("a");
    const auto* b = o.find("b");
    expect(a != nullptr && a->weight == odds::BigInt{3}, "gcd reduce first weight");
    expect(b != nullptr && b->weight == odds::BigInt{2}, "gcd reduce second weight");
}

void test_large_weight_and_add_odds() {
    StringOdds o{identity_hash};
    odds::BigInt huge{1};
    huge *= 1ull << 63;
    huge *= 4;  // 2^65
    expect(o.add("wide", huge).ok(), "weight beyond uint64");
    expect(o.total() == huge, "large total stored");

    StringOdds extra{identity_hash};
    expect(extra.add("x", odds::BigInt{2}).ok() && extra.add("y", odds::BigInt{2}).ok(),
           "seed injected bigint odds");
    expect(o.add_odds(extra, odds::BigInt{2}).ok(), "bigint add_odds");
    expect(o.exists_hash("x") && o.exists_hash("y"), "injected keys present");
}

void test_convolve_and_sample() {
    auto convolve = [](auto*, const StringOdds::Entry& a, const StringOdds::Entry& b) {
        return std::vector<StringOdds::Entry>{odds::make_entry_bigint<std::string, std::string>(
            a.data + b.data, a.data + b.data, odds::BigInt{1})};
    };
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, odds::NoHook, decltype(convolve)>
        left{identity_hash, {}, {}, {}, convolve};
    odds::OddsBigInt<std::string, std::string, decltype(identity_hash), odds::IdentityCopy,
                     odds::NoHook, odds::NoHook, decltype(convolve)>
        right{identity_hash, {}, {}, {}, convolve};
    expect(left.add("H", odds::BigInt{1}).ok() && left.add("T", odds::BigInt{1}).ok(), "left coin");
    expect(right.add("H", odds::BigInt{1}).ok() && right.add("T", odds::BigInt{1}).ok(),
           "right coin");
    expect(left.convolve(right).ok(), "bigint convolve");
    expect(left.size() == 4, "HH HT TH TT outcomes");
    expect(left.total() == odds::BigInt{4}, "convolve then gcd reduce");
    const auto drawn = left.sample();
    expect(drawn.has_value(), "bigint sample returns an entry");
}

}  // namespace

int main() {
    test_add_and_reduce();
    test_large_weight_and_add_odds();
    test_convolve_and_sample();
    return finish_tests("bigint_odds_test");
}
