#pragma once

namespace nori::math
{
float ease_in_sine(float t);
float ease_out_sine(float t);
float ease_in_out_sine(float t);

constexpr float ease_in_quad(float t)
{
    return t * t;
}

constexpr float ease_out_quad(float t)
{
    return t * (2.0f - t);
}

constexpr float ease_in_out_quad(float t)
{
    return t < 0.5f ? 2.0f * t * t : 1.0f - 2.0f * ease_in_quad(1.0f - t);
}

constexpr float ease_in_cubic(float t)
{
    return t * t * t;
}

constexpr float ease_out_cubic(float t)
{
    return 1.0f - ease_in_cubic(1.0f - t);
}

constexpr float ease_in_out_cubic(float t)
{
    return t < 0.5f ? 4.0f * ease_in_cubic(t) : 1.0f - 4.0f * ease_in_cubic(1.0f - t);
}

constexpr float ease_in_quart(float t)
{
    const float square{t * t};
    return square * square;
}

constexpr float ease_out_quart(float t)
{
    return 1.0f - ease_in_quart(1.0f - t);
}

constexpr float ease_in_out_quart(float t)
{
    return t < 0.5f ? 8.0f * ease_in_quart(t) : 1.0f - 8.0f * ease_in_quart(1.0f - t);
}

constexpr float ease_in_quint(float t)
{
    return ease_in_quart(t) * t;
}

constexpr float ease_out_quint(float t)
{
    return 1.0f - ease_in_quint(1.0f - t);
}

constexpr float ease_in_out_quint(float t)
{
    return t < 0.5f ? 16.0f * ease_in_quint(t) : 1.0f - 16.0f * ease_in_quint(1.0f - t);
}

float ease_in_expo(float t);
float ease_out_expo(float t);
float ease_in_out_expo(float t);

float ease_in_circ(float t);
float ease_out_circ(float t);
float ease_in_out_circ(float t);

constexpr float ease_in_back(float t)
{
    constexpr float overshoot{1.70158f};
    return t * t * (t + overshoot * (t - 1.0f));
}

constexpr float ease_out_back(float t)
{
    return 1.0f - ease_in_back(1.0f - t);
}

constexpr float ease_in_out_back(float t)
{
    constexpr float overshoot{1.70158f * 1.525f};
    const float x{2.0f * (t < 0.5f ? t : 1.0f - t)};
    const float value{0.5f * x * x * (x + overshoot * (x - 1.0f))};
    return t < 0.5f ? value : 1.0f - value;
}

float ease_in_elastic(float t);
float ease_out_elastic(float t);
float ease_in_out_elastic(float t);

constexpr float ease_out_bounce(float t)
{
    const float x{2.75f * t};
    if (x < 1.0f)
    {
        return x * x;
    }
    if (x < 2.0f)
    {
        return ease_in_quad(x - 1.5f) + 0.75f;
    }
    if (x < 2.5f)
    {
        return ease_in_quad(x - 2.25f) + 0.9375f;
    }
    return ease_in_quad(x - 2.625f) + 0.984375f;
}

constexpr float ease_in_bounce(float t)
{
    return 1.0f - ease_out_bounce(1.0f - t);
}

constexpr float ease_in_out_bounce(float t)
{
    return t < 0.5f ? 0.5f * ease_in_bounce(2.0f * t) : 0.5f + 0.5f * ease_out_bounce(2.0f * t - 1.0f);
}
} // namespace nori::math
