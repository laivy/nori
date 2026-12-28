#include <cmath>
#include <limits>

#include <nori/math/random.hpp>

namespace nori::math
{
random::random(std::uint32_t seed) :
    engine_{seed}
{
}

void random::seed(std::uint32_t value)
{
    engine_.seed(value);
}

std::uint32_t random::next_uint()
{
    return static_cast<std::uint32_t>(engine_());
}

std::uint32_t random::next_uint(std::uint32_t min, std::uint32_t max)
{
    const std::uint64_t range{std::uint64_t{max} - min + 1};
    constexpr std::uint64_t domain{std::uint64_t{1} << 32};
    const std::uint64_t limit{domain - domain % range};
    std::uint32_t value{next_uint()};
    while (value >= limit)
    {
        value = next_uint();
    }
    return min + static_cast<std::uint32_t>(value % range);
}

std::int32_t random::next_int(std::int32_t min, std::int32_t max)
{
    const std::uint32_t span{static_cast<std::uint32_t>(std::int64_t{max} - min)};
    return static_cast<std::int32_t>(std::int64_t{min} + next_uint(0, span));
}

float random::next_float()
{
    constexpr int bits{std::numeric_limits<float>::digits};
    constexpr float scale{1.0f / (1u << bits)};

    return static_cast<float>(next_uint() >> (32 - bits)) * scale;
}

float random::next_float(float min, float max)
{
    const float value{std::lerp(min, max, next_float())};
    return value < max ? value : std::nextafter(max, min);
}
} // namespace nori::math
