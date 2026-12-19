#pragma once
// Random scrambles with an explicit generator.
//
// Contract:
//  * ScrambleGenerator owns its state (xoshiro256**, seeded through splitmix64). There is no global state.
//  * The same seed produces the same sequence of scrambles on every platform and compiler: the generator and the
//  mapping
//    to faces and suffixes are implemented here and do not use std::uniform_int_distribution or rand().
//    The sequence is a documented property of this version; changing the algorithm changes the corpus.
//  * A generator is NOT safe for concurrent use. Give each thread its own instance (or guard one with a mutex).
//  * from_entropy() seeds from std::random_device mixed with the clock; use it when reproducibility is not wanted.
#include <cstdint>
#include <string>
#include <vector>

namespace cube {

class ScrambleGenerator {
public:
    explicit ScrambleGenerator(std::uint64_t seed) noexcept;
    static ScrambleGenerator from_entropy();

    // `count` moves (<= 0 gives an empty list): a face letter (U F B D R L) with an optional ' or 2; never two
    // consecutive turns of the same face. May throw std::bad_alloc.
    std::vector<std::string> scramble(int count);

    // Uniform integer in [0, bound), bound > 0 (rejection sampling, no modulo bias).
    std::uint32_t below(std::uint32_t bound) noexcept;

private:
    std::uint64_t next() noexcept;
    std::uint64_t s_[4];
};

}   // namespace cube
