#pragma once
#include <cstdint>
#include <random>

namespace nori::math
{
class random
{
public:
    explicit random(std::uint32_t seed);

    void seed(std::uint32_t value);

    std::uint32_t next_uint();
    std::uint32_t next_uint(std::uint32_t min, std::uint32_t max);
    std::int32_t next_int(std::int32_t min, std::int32_t max);
    float next_float();
    float next_float(float min, float max);

private:
    std::mt19937 engine_;
};
} // namespace nori::math
