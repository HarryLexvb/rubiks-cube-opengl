#include "random.h"

#include <chrono>
#include <random>

namespace cube {

namespace {
std::uint64_t splitmix64(std::uint64_t& x) noexcept {
    std::uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}
std::uint64_t rotl(std::uint64_t x, int k) noexcept { return (x << k) | (x >> (64 - k)); }
}   // namespace

ScrambleGenerator::ScrambleGenerator(std::uint64_t seed) noexcept {
    for (auto& word : s_) word = splitmix64(seed);   // splitmix64 never yields an all-zero state for four outputs
}

ScrambleGenerator ScrambleGenerator::from_entropy() {
    std::random_device device;
    std::uint64_t seed = (static_cast<std::uint64_t>(device()) << 32) ^ device();
    seed ^= static_cast<std::uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    return ScrambleGenerator(seed);
}

std::uint64_t ScrambleGenerator::next() noexcept {   // xoshiro256**
    const std::uint64_t result = rotl(s_[1] * 5, 7) * 9;
    const std::uint64_t t = s_[1] << 17;
    s_[2] ^= s_[0];
    s_[3] ^= s_[1];
    s_[1] ^= s_[2];
    s_[0] ^= s_[3];
    s_[2] ^= t;
    s_[3] = rotl(s_[3], 45);
    return result;
}

std::uint32_t ScrambleGenerator::below(std::uint32_t bound) noexcept {
    if (bound == 0) return 0;
    // Rejection of the biased tail of the 32-bit range
    const std::uint32_t limit = (std::uint32_t{0} - bound) % bound;   // 2^32 mod bound
    for (;;) {
        const std::uint32_t r = static_cast<std::uint32_t>(next() >> 32);
        if (r >= limit) return r % bound;
    }
}

std::vector<std::string> ScrambleGenerator::scramble(int count) {
    static const char faces[6] = {'U', 'F', 'B', 'D', 'R', 'L'};
    static const char* const suffixes[3] = {"", "'", "2"};
    std::vector<std::string> moves;
    if (count <= 0) return moves;
    moves.reserve(static_cast<std::size_t>(count));
    int previous = -1;
    while (static_cast<int>(moves.size()) < count) {
        const int face = static_cast<int>(below(6));
        if (face == previous) continue;
        previous = face;
        moves.push_back(std::string(1, faces[face]) + suffixes[below(3)]);
    }
    return moves;
}

}   // namespace cube
