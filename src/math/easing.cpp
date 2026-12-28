#include <cmath>
#include <numbers>

#include <nori/math/easing.hpp>

namespace nori::math
{
float ease_in_sine(float t)
{
    return t == 1.0f ? 1.0f : 1.0f - std::cos(t * (std::numbers::pi_v<float> / 2.0f));
}

float ease_out_sine(float t)
{
    return std::sin(t * (std::numbers::pi_v<float> / 2.0f));
}

float ease_in_out_sine(float t)
{
    return 0.5f * (1.0f - std::cos(t * std::numbers::pi_v<float>));
}

float ease_in_expo(float t)
{
    return t == 0.0f ? 0.0f : std::exp2(10.0f * (t - 1.0f));
}

float ease_out_expo(float t)
{
    return t == 1.0f ? 1.0f : 1.0f - std::exp2(-10.0f * t);
}

float ease_in_out_expo(float t)
{
    return t < 0.5f ? 0.5f * ease_in_expo(2.0f * t) : 0.5f + 0.5f * ease_out_expo(2.0f * t - 1.0f);
}

float ease_in_circ(float t)
{
    return t * t / (1.0f + std::sqrt((1.0f - t) * (1.0f + t)));
}

float ease_out_circ(float t)
{
    return std::sqrt(t * (2.0f - t));
}

float ease_in_out_circ(float t)
{
    return t < 0.5f ? 0.5f * ease_in_circ(2.0f * t) : 0.5f + 0.5f * ease_out_circ(2.0f * t - 1.0f);
}

float ease_in_elastic(float t)
{
    if (t == 0.0f || t == 1.0f)
    {
        return t;
    }
    const float x{10.0f * (t - 1.0f)};
    return std::exp2(x) * std::cos(x * (2.0f * std::numbers::pi_v<float> / 3.0f));
}

float ease_out_elastic(float t)
{
    return 1.0f - ease_in_elastic(1.0f - t);
}

float ease_in_out_elastic(float t)
{
    if (t == 0.0f || t == 1.0f)
    {
        return t;
    }
    const float x{20.0f * t - 10.0f};
    const float value{0.5f * std::exp2(-std::abs(x)) * std::cos(x * (2.0f * std::numbers::pi_v<float> / 4.5f))};
    return t < 0.5f ? value : 1.0f - value;
}
} // namespace nori::math
