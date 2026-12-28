#pragma once
#include <cstdint>
#include <optional>

#include <nori/math/vector.hpp>

namespace nori::audio
{
enum class attenuation_model : std::uint8_t
{
    inverse,
    linear,
    exponential,
    none
};

enum class positioning_mode : std::uint8_t
{
    absolute,
    relative
};

struct cone_desc
{
    float inner_angle_radians;
    float outer_angle_radians;
    float outer_gain;
};

struct listener_desc
{
    math::vec3 position;
    std::optional<math::vec3> forward;
    std::optional<math::vec3> up;
    math::vec3 velocity;
    std::optional<cone_desc> cone;
};

struct spatial_desc
{
    math::vec3 position;
    std::optional<math::vec3> direction;
    math::vec3 velocity;
    positioning_mode positioning;
    attenuation_model attenuation;
    std::optional<float> min_distance;
    std::optional<float> max_distance;
    std::optional<float> rolloff;
    float min_gain;
    std::optional<float> max_gain;
    std::optional<cone_desc> cone;
    float doppler_factor;
};
} // namespace nori::audio
