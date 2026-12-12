#pragma once

#include <cstdint>
#include <random>

inline std::uint32_t newGameplaySeed() {
    thread_local std::mt19937 random(std::random_device{}());
    return static_cast<std::uint32_t>(random());
}
