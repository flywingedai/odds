#include "odds/odds.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using Key = std::uint64_t;
using Entry = odds::EntryUint64<Key, Key>;

auto identity_hash = [](Key key) { return key; };

Key pair_key(Key a, Key b) { return (a << 32) | b; }

auto convolve_unique = [](auto*, const Entry& a, const Entry& b) {
    const Key key = pair_key(a.data, b.data);
    return std::vector<Entry>{{key, key, 1}};
};

auto convolve_colliding = [](auto*, const Entry& a, const Entry& b) {
    const Key key = (a.data + b.data) & 63u;
    return std::vector<Entry>{{key, key, 1}};
};

auto convolve_scaled = [](auto*, const Entry& a, const Entry& b) {
    const Key left = pair_key(a.data, b.data);
    const Key right = left ^ 0x9e3779b97f4a7c15ULL;
    return std::vector<Entry>{{left, left, 1}, {right, right, 1}};
};

auto convolve_dice_sum = [](auto*, const Entry& sum, const Entry& face) {
    const Key next = sum.data + face.data;
    return std::vector<Entry>{{next, next, 1}};
};

using PlainOdds = odds::OddsUint64<Key, Key, decltype(identity_hash)>;
using UniqueOdds =
    odds::OddsUint64<Key, Key, decltype(identity_hash), odds::IdentityCopy, odds::NoHook,
                     odds::NoHook, decltype(convolve_unique)>;
using CollideOdds =
    odds::OddsUint64<Key, Key, decltype(identity_hash), odds::IdentityCopy, odds::NoHook,
                     odds::NoHook, decltype(convolve_colliding)>;
using ScaledOdds =
    odds::OddsUint64<Key, Key, decltype(identity_hash), odds::IdentityCopy, odds::NoHook,
                     odds::NoHook, decltype(convolve_scaled)>;
using DiceOdds =
    odds::OddsUint64<Key, Key, decltype(identity_hash), odds::IdentityCopy, odds::NoHook,
                     odds::NoHook, decltype(convolve_dice_sum)>;

DiceOdds make_d6() {
    DiceOdds die{identity_hash, {}, {}, {}, convolve_dice_sum};
    for (Key face = 1; face <= 6; ++face) {
        die.add(face, 2);
    }
    return die;
}

DiceOdds roll_d6_sum(std::uint64_t rolls) {
    const DiceOdds die = make_d6();
    DiceOdds sum = die.copy();
    for (std::uint64_t i = 1; i < rolls; ++i) {
        if (!sum.convolve(die)) {
            return DiceOdds{identity_hash, {}, {}, {}, convolve_dice_sum};
        }
    }
    return sum;
}

template <class Odds>
Odds filled(std::uint64_t n) {
    Odds o{identity_hash};
    for (std::uint64_t i = 0; i < n; ++i) {
        o.add(i, 1);
    }
    return o;
}

template <class Odds, class ConvolveFn>
Odds filled_convolve(std::uint64_t n, ConvolveFn convolve) {
    Odds o{identity_hash, {}, {}, {}, convolve};
    for (std::uint64_t i = 0; i < n; ++i) {
        o.add(i, 1);
    }
    return o;
}

volatile std::uint64_t sink = 0;

template <class Fn>
double median_ms(int iters, Fn&& fn) {
    fn();
    std::vector<double> samples;
    samples.reserve(static_cast<std::size_t>(iters));
    for (int i = 0; i < iters; ++i) {
        const auto start = Clock::now();
        fn();
        const auto stop = Clock::now();
        samples.push_back(std::chrono::duration<double, std::milli>(stop - start).count());
    }
    std::sort(samples.begin(), samples.end());
    return samples[samples.size() / 2];
}

void report(const char* name, std::uint64_t n, int iters, double ms) {
    std::cout << name << "  n=" << n << "  iters=" << iters << "  median_ms=" << ms << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    const std::uint64_t n = argc > 1 ? static_cast<std::uint64_t>(std::stoull(argv[1])) : 64;
    const std::uint64_t rolls = argc > 2 ? static_cast<std::uint64_t>(std::stoull(argv[2])) : 24;
    const std::uint64_t scaled_n = std::min<std::uint64_t>(n, 6);
    const int iters = 5;

    report("add", n, iters, median_ms(iters, [&] {
               PlainOdds o{identity_hash};
               for (std::uint64_t i = 0; i < n; ++i) {
                   o.add(i, 1);
               }
               sink += o.total();
           }));

    const PlainOdds left_plain = filled<PlainOdds>(n);
    const PlainOdds right_plain = filled<PlainOdds>(n);
    report("merge", n, iters, median_ms(iters, [&] {
               PlainOdds o = left_plain.copy();
               o.merge(right_plain);
               sink += o.total();
           }));

    const UniqueOdds left_unique = filled_convolve<UniqueOdds>(n, convolve_unique);
    const UniqueOdds right_unique = filled_convolve<UniqueOdds>(n, convolve_unique);
    report("convolve_unique", n, iters, median_ms(iters, [&] {
               UniqueOdds o = left_unique.copy();
               o.convolve(right_unique);
               sink += o.size();
           }));

    const CollideOdds left_collide = filled_convolve<CollideOdds>(n, convolve_colliding);
    const CollideOdds right_collide = filled_convolve<CollideOdds>(n, convolve_colliding);
    report("convolve_colliding", n, iters, median_ms(iters, [&] {
               CollideOdds o = left_collide.copy();
               o.convolve(right_collide);
               sink += o.size();
           }));

    const ScaledOdds left_scaled = filled_convolve<ScaledOdds>(scaled_n, convolve_scaled);
    const ScaledOdds right_scaled = filled_convolve<ScaledOdds>(scaled_n, convolve_scaled);
    report("convolve_scaled", scaled_n, iters, median_ms(iters, [&] {
               ScaledOdds o = left_scaled.copy();
               o.convolve(right_scaled);
               sink += o.size();
           }));

    {
        const DiceOdds probe = roll_d6_sum(rolls);
        if (rolls > 1 && probe.size() == 0) {
            std::cerr << "convolve_d6_sum  n=" << rolls
                      << "  failed: finished uint64 weights overflow\n";
            return 1;
        }
    }
    report("convolve_d6_sum", rolls, iters, median_ms(iters, [&] {
               const DiceOdds sum = roll_d6_sum(rolls);
               sink += sum.size() + sum.total();
           }));

    return sink == 0 ? 1 : 0;
}
