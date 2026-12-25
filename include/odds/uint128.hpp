#pragma once

namespace odds {

/// 128-bit unsigned integer. GCC and Clang provide this as an extension;
/// the alias keeps `-Wpedantic` quiet at use sites.
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
using UInt128 = unsigned __int128;
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

}  // namespace odds
