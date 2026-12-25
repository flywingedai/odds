#include <odds/odds.hpp>
#include <odds/version.hpp>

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
    auto dist = odds::make_uint64<std::string, std::string>(hash);
    dist.add("heads", 1);
    dist.add("tails", 1);
    dist.reduce();
    return dist.size() == 2 ? 0 : 1;
}
