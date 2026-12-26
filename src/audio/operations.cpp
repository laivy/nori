#include <memory>
#include <utility>

#include <nori/audio/operations.hpp>

#include "context.hpp"

namespace
{
template <typename UniqueHandle, typename Handle>
nori::audio::result<UniqueHandle> to_unique(nori::audio::result<Handle> res)
{
    if (!res)
    {
        return std::unexpected{res.error()};
    }
    return UniqueHandle{*res, {}};
}

std::unique_ptr<nori::audio::context> instance;
} // namespace

namespace nori::audio::detail
{
void sound_deleter::operator()(sound_handle handle) const
{
    destroy(handle);
}

void bus_deleter::operator()(bus_handle handle) const
{
    destroy(handle);
}

void voice_deleter::operator()(voice_handle handle) const
{
    destroy(handle);
}
} // namespace nori::audio::detail

namespace nori::audio
{
result<void> initialize()
{
    if (instance)
    {
        return std::unexpected{error_code::backend_initialization_failed};
    }

    auto created{context::create()};
    if (!created)
    {
        return std::unexpected{created.error()};
    }

    instance = std::move(*created);
    return {};
}

void shutdown()
{
    instance.reset();
}

void update()
{
    instance->update();
}

float master_volume()
{
    return instance->master_volume();
}

void set_master_volume(float volume)
{
    instance->set_master_volume(volume);
}

bool is_master_muted()
{
    return instance->is_master_muted();
}

void set_master_muted(bool muted)
{
    instance->set_master_muted(muted);
}

void set_listener(const listener_desc& desc)
{
    instance->set_listener(desc);
}

void set_listener_position(math::vec3 position)
{
    instance->set_listener_position(position);
}

void set_listener_orientation(math::vec3 forward, math::vec3 up)
{
    instance->set_listener_orientation(forward, up);
}

void set_listener_velocity(math::vec3 velocity)
{
    instance->set_listener_velocity(velocity);
}

void set_listener_cone(cone_desc cone)
{
    instance->set_listener_cone(cone);
}

result<unique_sound_handle> create_sound(resource::audio_view audio, sound_load_mode mode)
{
    return to_unique<unique_sound_handle>(instance->create_sound(audio, mode));
}

void destroy(sound_handle handle)
{
    if (instance)
    {
        instance->destroy(handle);
    }
}

sound_info info(sound_handle handle)
{
    return instance->info(handle);
}

result<unique_bus_handle> create_bus(bus_desc desc)
{
    return to_unique<unique_bus_handle>(instance->create_bus(desc));
}

void destroy(bus_handle handle)
{
    if (instance)
    {
        instance->destroy(handle);
    }
}

float volume(bus_handle handle)
{
    return instance->volume(handle);
}

void set_volume(bus_handle handle, float volume)
{
    instance->set_volume(handle, volume);
}

bool is_muted(bus_handle handle)
{
    return instance->is_muted(handle);
}

void set_muted(bus_handle handle, bool muted)
{
    instance->set_muted(handle, muted);
}

void pause(bus_handle handle)
{
    instance->pause(handle);
}

void resume(bus_handle handle)
{
    instance->resume(handle);
}

bool is_paused(bus_handle handle)
{
    return instance->is_paused(handle);
}

result<void> play_one_shot(sound_handle sound, one_shot_desc desc)
{
    return instance->play_one_shot(sound, desc);
}

result<unique_voice_handle> play(sound_handle sound, voice_desc desc)
{
    return to_unique<unique_voice_handle>(instance->play(sound, desc));
}

void destroy(voice_handle handle)
{
    if (instance)
    {
        instance->destroy(handle);
    }
}

void pause(voice_handle handle)
{
    instance->pause(handle);
}

void resume(voice_handle handle)
{
    instance->resume(handle);
}

void stop(voice_handle handle)
{
    instance->stop(handle);
}

void exit_loop(voice_handle handle)
{
    instance->exit_loop(handle);
}

void seek(voice_handle handle, double seconds)
{
    instance->seek(handle, seconds);
}

bool is_playing(voice_handle handle)
{
    return instance->is_playing(handle);
}

bool is_paused(voice_handle handle)
{
    return instance->is_paused(handle);
}

bool is_finished(voice_handle handle)
{
    return instance->is_finished(handle);
}

double playback_position_seconds(voice_handle handle)
{
    return instance->playback_position_seconds(handle);
}

bool is_spatialized(voice_handle handle)
{
    return instance->is_spatialized(handle);
}

void set_volume(voice_handle handle, float volume)
{
    instance->set_volume(handle, volume);
}

void set_pitch(voice_handle handle, float pitch)
{
    instance->set_pitch(handle, pitch);
}

void set_pan(voice_handle handle, float pan)
{
    instance->set_pan(handle, pan);
}

void fade_volume(voice_handle handle, float target_volume, float duration_seconds)
{
    instance->fade_volume(handle, target_volume, duration_seconds);
}

void fade_out_and_stop(voice_handle handle, float duration_seconds)
{
    instance->fade_out_and_stop(handle, duration_seconds);
}

void set_position(voice_handle handle, math::vec3 position)
{
    instance->set_position(handle, position);
}

void set_direction(voice_handle handle, math::vec3 direction)
{
    instance->set_direction(handle, direction);
}

void set_velocity(voice_handle handle, math::vec3 velocity)
{
    instance->set_velocity(handle, velocity);
}

void set_positioning(voice_handle handle, positioning_mode mode)
{
    instance->set_positioning(handle, mode);
}

void set_attenuation_model(voice_handle handle, attenuation_model model)
{
    instance->set_attenuation_model(handle, model);
}

void set_distance_range(voice_handle handle, float min_distance, float max_distance)
{
    instance->set_distance_range(handle, min_distance, max_distance);
}

void set_rolloff(voice_handle handle, float rolloff)
{
    instance->set_rolloff(handle, rolloff);
}

void set_gain_range(voice_handle handle, float min_gain, float max_gain)
{
    instance->set_gain_range(handle, min_gain, max_gain);
}

void set_cone(voice_handle handle, cone_desc cone)
{
    instance->set_cone(handle, cone);
}

void set_doppler_factor(voice_handle handle, float factor)
{
    instance->set_doppler_factor(handle, factor);
}
} // namespace nori::audio
