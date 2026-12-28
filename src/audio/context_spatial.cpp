#include <cassert>
#include <cmath>
#include <limits>
#include <numbers>

#include "context.hpp"

namespace
{
ma_vec3f to_backend_vec3(nori::math::vec3 value)
{
    return ma_vec3f{value.x, value.y, -value.z};
}

ma_positioning to_ma_positioning(nori::audio::positioning_mode mode)
{
    switch (mode)
    {
    case nori::audio::positioning_mode::absolute:
    {
        return ma_positioning_absolute;
    }
    case nori::audio::positioning_mode::relative:
    {
        return ma_positioning_relative;
    }
    default:
        return ma_positioning_absolute;
    }
}

ma_attenuation_model to_ma_attenuation_model(nori::audio::attenuation_model model)
{
    switch (model)
    {
    case nori::audio::attenuation_model::inverse:
    {
        return ma_attenuation_model_inverse;
    }
    case nori::audio::attenuation_model::linear:
    {
        return ma_attenuation_model_linear;
    }
    case nori::audio::attenuation_model::exponential:
    {
        return ma_attenuation_model_exponential;
    }
    case nori::audio::attenuation_model::none:
    {
        return ma_attenuation_model_none;
    }
    default:
        return ma_attenuation_model_inverse;
    }
}

constexpr float two_pi{2.0f * std::numbers::pi_v<float>};
constexpr float min_direction_length_squared{1e-12f};
constexpr ma_uint32 default_listener_index{0};
constexpr nori::math::vec3 default_forward{0.0f, 0.0f, 1.0f};
constexpr nori::math::vec3 default_up{0.0f, 1.0f, 0.0f};
constexpr nori::audio::cone_desc default_cone{two_pi, two_pi, 0.0f};

bool is_valid_vec3(nori::math::vec3 value)
{
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

bool is_valid_direction(nori::math::vec3 value)
{
    return is_valid_vec3(value) && nori::math::length_squared(value) > min_direction_length_squared;
}

bool is_valid_positioning_mode(nori::audio::positioning_mode mode)
{
    switch (mode)
    {
    case nori::audio::positioning_mode::absolute:
    case nori::audio::positioning_mode::relative:
    {
        return true;
    }
    default:
        return false;
    }
}

bool is_valid_attenuation_model(nori::audio::attenuation_model model)
{
    switch (model)
    {
    case nori::audio::attenuation_model::inverse:
    case nori::audio::attenuation_model::linear:
    case nori::audio::attenuation_model::exponential:
    case nori::audio::attenuation_model::none:
    {
        return true;
    }
    default:
        return false;
    }
}

bool is_valid_distance_range(float min_distance, float max_distance)
{
    return std::isfinite(min_distance) && std::isfinite(max_distance) && min_distance > 0.0f && max_distance >= min_distance;
}

bool is_valid_rolloff(float rolloff)
{
    return std::isfinite(rolloff) && rolloff >= 0.0f;
}

bool is_valid_gain_range(float min_gain, float max_gain)
{
    return std::isfinite(min_gain) && std::isfinite(max_gain) && min_gain >= 0.0f && max_gain >= min_gain;
}

bool is_valid_cone(nori::audio::cone_desc cone)
{
    return std::isfinite(cone.inner_angle_radians) && std::isfinite(cone.outer_angle_radians) && std::isfinite(cone.outer_gain) && cone.inner_angle_radians >= 0.0f && cone.outer_angle_radians >= cone.inner_angle_radians && cone.outer_angle_radians <= two_pi && cone.outer_gain >= 0.0f && cone.outer_gain <= 1.0f;
}

bool is_valid_doppler_factor(float factor)
{
    return std::isfinite(factor) && factor >= 0.0f;
}
} // namespace

namespace nori::audio
{
void context::set_listener(const listener_desc& desc)
{
    const math::vec3 forward{desc.forward.value_or(default_forward)};
    const math::vec3 up{desc.up.value_or(default_up)};
    const cone_desc cone{desc.cone.value_or(default_cone)};

    const ma_vec3f pos{to_backend_vec3(desc.position)};
    const ma_vec3f fwd{to_backend_vec3(math::normalize(forward))};
    const ma_vec3f world_up{to_backend_vec3(math::normalize(up))};
    const ma_vec3f vel{to_backend_vec3(desc.velocity)};

    ma_engine_listener_set_position(engine_.get(), default_listener_index, pos.x, pos.y, pos.z);
    ma_engine_listener_set_direction(engine_.get(), default_listener_index, fwd.x, fwd.y, fwd.z);
    ma_engine_listener_set_world_up(engine_.get(), default_listener_index, world_up.x, world_up.y, world_up.z);
    ma_engine_listener_set_velocity(engine_.get(), default_listener_index, vel.x, vel.y, vel.z);
    ma_engine_listener_set_cone(engine_.get(), default_listener_index, cone.inner_angle_radians, cone.outer_angle_radians, cone.outer_gain);
}

void context::set_listener_position(math::vec3 position)
{
    const ma_vec3f pos{to_backend_vec3(position)};
    ma_engine_listener_set_position(engine_.get(), default_listener_index, pos.x, pos.y, pos.z);
}

void context::set_listener_orientation(math::vec3 forward, math::vec3 up)
{
    const ma_vec3f fwd{to_backend_vec3(math::normalize(forward))};
    const ma_vec3f world_up{to_backend_vec3(math::normalize(up))};
    ma_engine_listener_set_direction(engine_.get(), default_listener_index, fwd.x, fwd.y, fwd.z);
    ma_engine_listener_set_world_up(engine_.get(), default_listener_index, world_up.x, world_up.y, world_up.z);
}

void context::set_listener_velocity(math::vec3 velocity)
{
    const ma_vec3f vel{to_backend_vec3(velocity)};
    ma_engine_listener_set_velocity(engine_.get(), default_listener_index, vel.x, vel.y, vel.z);
}

void context::set_listener_cone(cone_desc cone)
{
    ma_engine_listener_set_cone(engine_.get(), default_listener_index, cone.inner_angle_radians, cone.outer_angle_radians, cone.outer_gain);
}

void context::set_position(voice_handle handle, math::vec3 position)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        const ma_vec3f pos{to_backend_vec3(position)};
        ma_sound_set_position(sound, pos.x, pos.y, pos.z);
    }
}

void context::set_direction(voice_handle handle, math::vec3 direction)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        const ma_vec3f dir{to_backend_vec3(math::normalize(direction))};
        ma_sound_set_direction(sound, dir.x, dir.y, dir.z);
    }
}

void context::set_velocity(voice_handle handle, math::vec3 velocity)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        const ma_vec3f vel{to_backend_vec3(velocity)};
        ma_sound_set_velocity(sound, vel.x, vel.y, vel.z);
    }
}

void context::set_positioning(voice_handle handle, positioning_mode mode)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        ma_sound_set_positioning(sound, to_ma_positioning(mode));
    }
}

void context::set_attenuation_model(voice_handle handle, attenuation_model model)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        ma_sound_set_attenuation_model(sound, to_ma_attenuation_model(model));
    }
}

void context::set_distance_range(voice_handle handle, float min_distance, float max_distance)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        ma_sound_set_min_distance(sound, min_distance);
        ma_sound_set_max_distance(sound, max_distance);
    }
}

void context::set_rolloff(voice_handle handle, float rolloff)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        ma_sound_set_rolloff(sound, rolloff);
    }
}

void context::set_gain_range(voice_handle handle, float min_gain, float max_gain)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        ma_sound_set_min_gain(sound, min_gain);
        ma_sound_set_max_gain(sound, max_gain);
    }
}

void context::set_cone(voice_handle handle, cone_desc cone)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        ma_sound_set_cone(sound, cone.inner_angle_radians, cone.outer_angle_radians, cone.outer_gain);
    }
}

void context::set_doppler_factor(voice_handle handle, float factor)
{
    if (ma_sound* const sound{active_spatial_sound(handle)})
    {
        ma_sound_set_doppler_factor(sound, factor);
    }
}

result<context::validated_spatial> context::validate_spatial(const spatial_desc& desc)
{
    const math::vec3 raw_direction{desc.direction.value_or(default_forward)};
    const float min_distance{desc.min_distance.value_or(1.0f)};
    const float max_distance{desc.max_distance.value_or(std::numeric_limits<float>::max())};
    const float rolloff{desc.rolloff.value_or(1.0f)};
    const float max_gain{desc.max_gain.value_or(1.0f)};
    const cone_desc cone{desc.cone.value_or(default_cone)};

    if (!is_valid_vec3(desc.position) || !is_valid_direction(raw_direction) || !is_valid_vec3(desc.velocity) || !is_valid_positioning_mode(desc.positioning) || !is_valid_attenuation_model(desc.attenuation) || !is_valid_distance_range(min_distance, max_distance) || !is_valid_rolloff(rolloff) || !is_valid_gain_range(desc.min_gain, max_gain) || !is_valid_cone(cone) || !is_valid_doppler_factor(desc.doppler_factor))
    {
        return std::unexpected{error_code::invalid_argument};
    }

    return validated_spatial{
        .position = desc.position,
        .direction = math::normalize(raw_direction),
        .velocity = desc.velocity,
        .positioning = desc.positioning,
        .attenuation = desc.attenuation,
        .min_distance = min_distance,
        .max_distance = max_distance,
        .rolloff = rolloff,
        .min_gain = desc.min_gain,
        .max_gain = max_gain,
        .cone = cone,
        .doppler_factor = desc.doppler_factor
    };
}

void context::apply_spatial_settings(ma_sound& sound, const validated_spatial& spatial)
{
    const ma_vec3f pos{to_backend_vec3(spatial.position)};
    const ma_vec3f dir{to_backend_vec3(spatial.direction)};
    const ma_vec3f vel{to_backend_vec3(spatial.velocity)};

    ma_sound_set_position(&sound, pos.x, pos.y, pos.z);
    ma_sound_set_direction(&sound, dir.x, dir.y, dir.z);
    ma_sound_set_velocity(&sound, vel.x, vel.y, vel.z);
    ma_sound_set_positioning(&sound, to_ma_positioning(spatial.positioning));
    ma_sound_set_attenuation_model(&sound, to_ma_attenuation_model(spatial.attenuation));
    ma_sound_set_min_distance(&sound, spatial.min_distance);
    ma_sound_set_max_distance(&sound, spatial.max_distance);
    ma_sound_set_rolloff(&sound, spatial.rolloff);
    ma_sound_set_min_gain(&sound, spatial.min_gain);
    ma_sound_set_max_gain(&sound, spatial.max_gain);
    ma_sound_set_cone(&sound, spatial.cone.inner_angle_radians, spatial.cone.outer_angle_radians, spatial.cone.outer_gain);
    ma_sound_set_doppler_factor(&sound, spatial.doppler_factor);
}

ma_sound* context::active_spatial_sound(voice_handle handle)
{
    assert(voices_.contains(handle));
    voice_entry& entry{voices_[handle]};
    if (!entry.spatialized || is_voice_backend_finished(entry))
    {
        return nullptr;
    }
    return &entry.instance->sound;
}
} // namespace nori::audio
