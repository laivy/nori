#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <miniaudio.h>

#include <nori/audio/bus.hpp>
#include <nori/audio/error_code.hpp>
#include <nori/audio/sound.hpp>
#include <nori/audio/spatial.hpp>
#include <nori/audio/voice.hpp>
#include <nori/core/slot_map.hpp>
#include <nori/math/vector.hpp>
#include <nori/resource/audio.hpp>

namespace nori::audio
{
class context
{
public:
    ~context();

    context(const context&) = delete;
    context(context&&) = delete;
    context& operator=(const context&) = delete;
    context& operator=(context&&) = delete;

    static result<std::unique_ptr<context>> create();

    void update();

    float master_volume() const;
    void set_master_volume(float volume);
    bool is_master_muted() const;
    void set_master_muted(bool muted);

    void set_listener(const listener_desc& desc);
    void set_listener_position(math::vec3 position);
    void set_listener_orientation(math::vec3 forward, math::vec3 up);
    void set_listener_velocity(math::vec3 velocity);
    void set_listener_cone(cone_desc cone);

    result<sound_handle> create_sound(resource::audio_view audio, sound_load_mode mode);
    void destroy(sound_handle handle);
    sound_info info(sound_handle handle) const;

    result<bus_handle> create_bus(bus_desc desc);
    void destroy(bus_handle handle);

    float volume(bus_handle handle) const;
    void set_volume(bus_handle handle, float volume);
    bool is_muted(bus_handle handle) const;
    void set_muted(bus_handle handle, bool muted);

    void pause(bus_handle handle);
    void resume(bus_handle handle);
    bool is_paused(bus_handle handle) const;

    result<void> play_one_shot(sound_handle sound, one_shot_desc desc);
    result<voice_handle> play(sound_handle sound, voice_desc desc);
    void destroy(voice_handle handle);

    void pause(voice_handle handle);
    void resume(voice_handle handle);
    void stop(voice_handle handle);
    void exit_loop(voice_handle handle);
    void seek(voice_handle handle, double seconds);

    bool is_playing(voice_handle handle) const;
    bool is_paused(voice_handle handle) const;
    bool is_finished(voice_handle handle) const;
    double playback_position_seconds(voice_handle handle) const;
    bool is_spatialized(voice_handle handle) const;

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

private:
    enum class sound_source_type : std::uint8_t
    {
        pcm,
        memory_stream
    };

    struct sound_data
    {
        sound_source_type type;
        sample_format format;
        std::uint32_t sample_rate;
        std::uint16_t channels;
        ma_encoding_format stream_encoding;
        std::uint64_t frame_count;
        std::vector<std::byte> bytes;
    };

    struct bus_entry
    {
        std::unique_ptr<ma_sound_group> group;
        bus_handle parent;
        float volume;
        bool muted;
        bool paused;
    };

    struct voice_instance
    {
        voice_instance();
        ~voice_instance();

        voice_instance(const voice_instance&) = delete;
        voice_instance(voice_instance&&) = delete;
        voice_instance& operator=(const voice_instance&) = delete;
        voice_instance& operator=(voice_instance&&) = delete;

        std::unique_ptr<ma_audio_buffer_ref> buffer;
        std::unique_ptr<ma_decoder> decoder;
        ma_sound sound;
        bool sound_initialized;
    };

    struct validated_spatial
    {
        math::vec3 position;
        math::vec3 direction;
        math::vec3 velocity;
        positioning_mode positioning;
        attenuation_model attenuation;
        float min_distance;
        float max_distance;
        float rolloff;
        float min_gain;
        float max_gain;
        cone_desc cone;
        float doppler_factor;
    };

    struct voice_entry
    {
        std::shared_ptr<const sound_data> sound;
        std::unique_ptr<voice_instance> instance;
        bus_handle bus;
        float volume;
        bool fading;
        bool fade_out_stopping;
        bool looping;
        bool paused;
        bool stopped;
        bool backend_running;
        bool spatialized;
    };

    struct one_shot_entry
    {
        std::shared_ptr<const sound_data> sound;
        std::unique_ptr<voice_instance> instance;
        bus_handle bus;
        bool backend_running;
    };

    struct validated_playback
    {
        std::shared_ptr<const sound_data> sound;
        float volume;
        float pitch;
        float pan;
        std::optional<validated_spatial> spatial;
    };

    struct voice_instance_desc
    {
        bus_handle bus;
        bool looping;
        bool start_immediately;
        std::optional<std::uint64_t> loop_start_frame;
        std::optional<std::uint64_t> loop_end_frame;
    };

    explicit context(std::unique_ptr<ma_engine> engine);

    static bool is_valid_volume(float value);
    static result<validated_spatial> validate_spatial(const spatial_desc& desc);
    static void apply_spatial_settings(ma_sound& sound, const validated_spatial& spatial);
    static void reset_voice_entry(voice_entry& entry);

    result<sound_handle> create_pcm_sound(resource::audio_view audio);
    result<sound_handle> create_encoded_sound(resource::audio_view audio, sound_load_mode mode, ma_encoding_format encoding);

    ma_node* destination_node(bus_handle bus) const;
    std::uint32_t bus_depth(bus_handle bus) const;
    bool is_bus_hierarchy_paused(bus_handle bus) const;

    ma_sound* active_spatial_sound(voice_handle handle);

    bool is_voice_backend_finished(const voice_entry& entry) const;
    void sync_pause_states();
    void reap_finished_one_shots();
    void reap_finished_fade_outs();
    result<validated_playback> validate_playback(sound_handle sound, bus_handle bus, std::optional<float> volume, std::optional<float> pitch, float pan, const std::optional<spatial_desc>& spatial) const;
    result<std::unique_ptr<voice_instance>> create_voice_instance(const validated_playback& playback, const voice_instance_desc& desc);

    template <typename Predicate>
    void erase_one_shots(Predicate&& predicate)
    {
        for (std::size_t i{one_shots_.size()}; i > 0; --i)
        {
            if (predicate(one_shots_[i - 1]))
            {
                if (i != one_shots_.size())
                {
                    std::swap(one_shots_[i - 1], one_shots_.back());
                }
                one_shots_.pop_back();
            }
        }
    }

    std::unique_ptr<ma_engine> engine_;

    float master_volume_;
    bool master_muted_;

    core::slot_map<sound_handle, std::shared_ptr<const sound_data>> sounds_;
    core::slot_map<bus_handle, bus_entry> buses_;
    core::slot_map<voice_handle, voice_entry> voices_;
    std::vector<one_shot_entry> one_shots_;
};
} // namespace nori::audio
