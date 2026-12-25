#include "odds/odds.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using Key = std::uint64_t;
using Entry = odds::EntryLongDouble<Key, Key>;

auto identity_hash = [](Key key) { return key; };

auto convolve_dice_sum = [](auto*, const Entry& sum, const Entry& face) {
    const Key next = sum.data + face.data;
    return std::vector<Entry>{{next, next, 1.0L}};
};

using DiceOdds =
    odds::OddsLongDouble<Key, Key, decltype(identity_hash), odds::IdentityCopy, odds::NoHook,
                         odds::NoHook, decltype(convolve_dice_sum)>;

DiceOdds make_die(Key sides) {
    DiceOdds die{identity_hash, {}, {}, {}, convolve_dice_sum};
    for (Key face = 1; face <= sides; ++face) {
        die.add(face, 2.0L);
    }
    return die;
}

std::vector<Key> random_die_sides(std::uint64_t rolls, std::uint64_t seed) {
    std::mt19937_64 rng{seed};
    std::uniform_int_distribution<Key> sides(4, 20);
    std::vector<Key> chosen;
    chosen.reserve(static_cast<std::size_t>(rolls));
    for (std::uint64_t i = 0; i < rolls; ++i) {
        chosen.push_back(sides(rng));
    }
    return chosen;
}

DiceOdds roll_mixed_sum(const std::vector<Key>& sides) {
    if (sides.empty()) {
        return DiceOdds{identity_hash, {}, {}, {}, convolve_dice_sum};
    }
    DiceOdds sum = make_die(sides.front());
    for (std::size_t i = 1; i < sides.size(); ++i) {
        const DiceOdds die = make_die(sides[i]);
        if (!sum.convolve(die)) {
            return DiceOdds{identity_hash, {}, {}, {}, convolve_dice_sum};
        }
    }
    return sum;
}

volatile long double sink = 0.0L;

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
    const std::uint64_t rolls = argc > 1 ? static_cast<std::uint64_t>(std::stoull(argv[1])) : 64;
    const std::uint64_t seed = argc > 2 ? static_cast<std::uint64_t>(std::stoull(argv[2])) : 1;
    const int iters = 5;
    const std::vector<Key> sides = random_die_sides(rolls, seed);

    std::cout << "convolve_mixed_dice  sides=";
    for (std::size_t i = 0; i < sides.size(); ++i) {
        if (i != 0) {
            std::cout << ',';
        }
        std::cout << sides[i];
    }
    std::cout << '\n';

    {
        const DiceOdds probe = roll_mixed_sum(sides);
        if (rolls > 1 && (probe.size() == 0 || !std::isfinite(probe.total()))) {
            std::cerr << "convolve_mixed_dice  n=" << rolls
                      << "  failed: long double convolution produced an empty or non-finite result\n";
            return 1;
        }
        std::cout << "convolve_mixed_dice  outcomes=" << probe.size() << "  total=" << probe.total()
                  << '\n';
    }
    report("convolve_mixed_dice", rolls, iters, median_ms(iters, [&] {
               const DiceOdds sum = roll_mixed_sum(sides);
               sink += static_cast<long double>(sum.size()) + sum.total();
           }));

    return sink == 0.0L ? 1 : 0;
}
