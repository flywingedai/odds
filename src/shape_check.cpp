#include "odds/odds.hpp"

#include <cstring>
#include <string>

int main() {
    if (ODDS_VERSION_MAJOR != 0 || ODDS_VERSION_MINOR != 1 || ODDS_VERSION_PATCH != 0) {
        return 1;
    }
    if (std::strcmp(ODDS_VERSION, "0.1.0") != 0) {
        return 1;
    }

    auto hash = [](const std::string& s) { return s; };
    odds::OddsUint64<std::string, std::string, decltype(hash)> uint_odds{hash};
    odds::OddsFloat64<std::string, std::string, decltype(hash)> float_odds{hash};
    odds::OddsLongDouble<std::string, std::string, decltype(hash)> long_odds{hash};
    odds::OddsBigInt<std::string, std::string, decltype(hash)> bigint_odds{hash};

    uint_odds.add("heads", 1);
    uint_odds.add("tails", 1);
    uint_odds.reduce();
    const auto drawn = uint_odds.sample();
    if (!drawn || uint_odds.size() != 2) {
        return 1;
    }

    if (!float_odds.add("heads", 0.5) || !float_odds.add("tails", 0.5)) {
        return 1;
    }
    float_odds.reduce();
    if (float_odds.total() != 2.0 || float_odds.size() != 2) {
        return 1;
    }

    if (!long_odds.add("heads", 0.5L) || !long_odds.add("tails", 0.5L)) {
        return 1;
    }
    long_odds.reduce();
    if (long_odds.total() != 2.0L || long_odds.size() != 2) {
        return 1;
    }

    if (!bigint_odds.add("heads", odds::BigInt{1}) ||
        !bigint_odds.add("tails", odds::BigInt{1})) {
        return 1;
    }
    bigint_odds.reduce();
    if (bigint_odds.total() != odds::BigInt{2} || bigint_odds.size() != 2) {
        return 1;
    }
    return 0;
}
