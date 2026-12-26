#pragma once

#include <nori/audio/bus.hpp>
#include <nori/audio/error_code.hpp>
#include <nori/audio/sound.hpp>
#include <nori/audio/spatial.hpp>
#include <nori/audio/voice.hpp>
#include <nori/math/vector.hpp>
#include <nori/resource/audio.hpp>

namespace nori::audio
{
result<void> initialize();
void shutdown();
void update();

float master_volume();
void set_master_volume(float volume);
bool is_master_muted();
void set_master_muted(bool muted);

void set_listener(const listener_desc& desc);
void set_listener_position(math::vec3 position);
void set_listener_orientation(math::vec3 forward, math::vec3 up = {0.0f, 1.0f, 0.0f});
void set_listener_velocity(math::vec3 velocity);
void set_listener_cone(cone_desc cone);

result<unique_sound_handle> create_sound(resource::audio_view audio, sound_load_mode mode = sound_load_mode::decode);
void destroy(sound_handle handle);
sound_info info(sound_handle handle);

result<unique_bus_handle> create_bus(bus_desc desc = {});
void destroy(bus_handle handle);

float volume(bus_handle handle);
void set_volume(bus_handle handle, float volume);
bool is_muted(bus_handle handle);
void set_muted(bus_handle handle, bool muted);

void pause(bus_handle handle);
void resume(bus_handle handle);
bool is_paused(bus_handle handle);

result<void> play_one_shot(sound_handle sound, one_shot_desc desc = {});
result<unique_voice_handle> play(sound_handle sound, voice_desc desc = {});
void destroy(voice_handle handle);

void pause(voice_handle handle);
void resume(voice_handle handle);
void stop(voice_handle handle);
void exit_loop(voice_handle handle);
void seek(voice_handle handle, double seconds);

bool is_playing(voice_handle handle);
bool is_paused(voice_handle handle);
bool is_finished(voice_handle handle);
double playback_position_seconds(voice_handle handle);
bool is_spatialized(voice_handle handle);

void set_volume(voice_handle handle, float volume);
void set_pitch(voice_handle handle, float pitch);
void set_pan(voice_handle handle, float pan);

void fade_volume(voice_handle handle, float target_volume, float duration_seconds);
void fade_out_and_stop(voice_handle handle, float duration_seconds);

void set_position(voice_handle handle, math::vec3 position);
void set_direction(voice_handle handle, math::vec3 direction);
void set_velocity(voice_handle handle, math::vec3 velocity);
void set_positioning(voice_handle handle, positioning_mode mode);

void set_attenuation_model(voice_handle handle, attenuation_model model);
void set_distance_range(voice_handle handle, float min_distance, float max_distance);
void set_rolloff(voice_handle handle, float rolloff);
void set_gain_range(voice_handle handle, float min_gain, float max_gain);

void set_cone(voice_handle handle, cone_desc cone);
void set_doppler_factor(voice_handle handle, float factor);
} // namespace nori::audio
