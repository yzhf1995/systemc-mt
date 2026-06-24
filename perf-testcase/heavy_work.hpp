#ifndef HEAVY_WORK_HPP
#define HEAVY_WORK_HPP

#include <cstdint>

// Volatile sink to prevent compiler optimization
volatile uint64_t g_sink = 0;

// Perform heavy computation to simulate real modeling workload.
// Iterates a simple hash computation `iterations` times.
// This is deterministic and thread-safe (no shared state).
inline void heavy_work(uint32_t iterations)
{
    uint64_t hash = 0x9e3779b97f4a7c15ULL;
    for (uint32_t i = 0; i < iterations; ++i) {
        hash ^= (uint64_t)i * 0x100000001b3ULL;
        hash *= 0x100000001b3ULL;
        hash ^= hash >> 33;
    }
    g_sink ^= hash;
}

#endif // HEAVY_WORK_HPP
