#pragma once
// Deterministic RNG. One seeded stream per world so procedural events,
// loot rolls and weather are reproducible from a save file's seed.

#include <cstdint>
#include <random>

namespace ow {

class Rng {
public:
    explicit Rng(uint64_t seed = 0) : engine_(seed ? seed : std::random_device{}()) {}

    void reseed(uint64_t seed) { engine_.seed(seed); }

    int rollInt(int lo, int hi) { // inclusive
        return std::uniform_int_distribution<int>(lo, hi)(engine_);
    }
    float rollFloat(float lo = 0.f, float hi = 1.f) {
        return std::uniform_real_distribution<float>(lo, hi)(engine_);
    }
    bool chance(float probability) { return rollFloat() < probability; }

private:
    std::mt19937_64 engine_;
};

} // namespace ow
