#pragma once
// Deterministic, platform-independent RNG. std:: distributions differ between
// libstdc++, libc++ and MSVC, so the engine never uses them: the same seed must
// produce the same drum part on macOS and Windows.
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <vector>

namespace mdm {

inline uint64_t splitmix64(uint64_t& x) {
    uint64_t z = (x += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

inline uint64_t hashCombine(uint64_t a, uint64_t b) {
    uint64_t x = a ^ (b + 0x9E3779B97F4A7C15ull + (a << 6) + (a >> 2));
    return splitmix64(x);
}

inline uint64_t hashString(const std::string& s) {
    uint64_t h = 1469598103934665603ull;
    for (char c : s) { h ^= static_cast<uint64_t>(static_cast<unsigned char>(c)); h *= 1099511628211ull; }
    return h;
}

class Rng {
public:
    explicit Rng(uint64_t seed = 1) { reseed(seed); }
    void reseed(uint64_t seed) {
        uint64_t x = seed;
        for (auto& v : s_) v = splitmix64(x);
        hasSpare_ = false;
    }
    uint64_t next() {
        const uint64_t result = rotl(s_[1] * 5, 7) * 9;
        const uint64_t t = s_[1] << 17;
        s_[2] ^= s_[0]; s_[3] ^= s_[1]; s_[1] ^= s_[2]; s_[0] ^= s_[3];
        s_[2] ^= t; s_[3] = rotl(s_[3], 45);
        return result;
    }
    double uniform() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }
    double uniform(double lo, double hi) { return lo + (hi - lo) * uniform(); }
    int range(int lo, int hiInclusive) {
        if (hiInclusive <= lo) return lo;
        return lo + static_cast<int>(next() % static_cast<uint64_t>(hiInclusive - lo + 1));
    }
    bool chance(double p) { return uniform() < p; }
    double gaussian() {
        if (hasSpare_) { hasSpare_ = false; return spare_; }
        double u, v, s;
        do { u = uniform() * 2.0 - 1.0; v = uniform() * 2.0 - 1.0; s = u * u + v * v; } while (s >= 1.0 || s <= 0.0);
        const double m = std::sqrt(-2.0 * std::log(s) / s);
        spare_ = v * m; hasSpare_ = true;
        return u * m;
    }
    // Returns an index chosen with probability proportional to weights (all zero → 0).
    size_t weighted(const std::vector<double>& w) {
        double total = 0; for (double x : w) total += x > 0 ? x : 0;
        if (total <= 0) return 0;
        double r = uniform() * total;
        for (size_t i = 0; i < w.size(); ++i) { double x = w[i] > 0 ? w[i] : 0; if (r < x) return i; r -= x; }
        return w.size() - 1;
    }
    template <typename T> const T& pick(const std::vector<T>& v) { return v[static_cast<size_t>(range(0, static_cast<int>(v.size()) - 1))]; }
    Rng fork(uint64_t salt) { return Rng(hashCombine(next(), salt)); }

private:
    static uint64_t rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
    uint64_t s_[4]{};
    bool hasSpare_ = false;
    double spare_ = 0;
};

}  // namespace mdm
