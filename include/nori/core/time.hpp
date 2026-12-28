#pragma once
#include <cstdint>

namespace nori::core
{
struct frame_time
{
    double elapsed_seconds;
    double unscaled_elapsed_seconds;
    float delta_seconds;
    float unscaled_delta_seconds;
};

struct fixed_time
{
    std::uint64_t tick;
    double elapsed_seconds;
    float delta_seconds;
};
} // namespace nori::core
