#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

#include "context.hpp"

namespace
{
struct loop_frame_range
{
    std::optional<std::uint64_t> start;
    std::optional<std::uint64_t> end;
};

ma_format to_ma_format(nori::audio::sample_format format)
{
    switch (format)
    {
    case nori::audio::sample_format::pcm_s16:
    {
        return ma_format_s16;
    }
    case nori::audio::sample_format::pcm_f32:
    {
        return ma_format_f32;
    }
    default:
        return ma_format_unknown;
    }
}

bool is_valid_pitch(float value)
{
    return std::isfinite(value) && value >= nori::audio::min_pitch && value <= nori::audio::max_pitch;
}

bool is_valid_pan(float value)
{
    return std::isfinite(value) && value >= -1.0f && value <= 1.0f;
}

ma_uint64 duration_to_frames(float duration_seconds, ma_uint32 sample_rate)
{
    if (duration_seconds <= 0.0f || sample_rate == 0)
    {
        return 0;
    }
    return std::max<ma_uint64>(1, static_cast<ma_uint64>(std::llround(static_cast<double>(duration_seconds) * static_cast<double>(sample_rate))));
}

nori::audio::result<loop_frame_range> resolve_loop_frames(std::optional<double> start_seconds, std::optional<double> end_seconds, std::uint32_t sample_rate, std::uint64_t frame_count)
{
    loop_frame_range range{};
    const double rate{static_cast<double>(sample_rate)};

    if (start_seconds)
    {
        if (!std::isfinite(*start_seconds) || *start_seconds < 0.0)
        {
            return std::unexpected{nori::audio::error_code::invalid_argument};
        }
        const std::uint64_t beg{static_cast<std::uint64_t>(std::llround(*start_seconds * rate))};
        if (beg >= frame_count)
        {
            return std::unexpected{nori::audio::error_code::invalid_argument};
        }
        range.start = beg;
    }

    if (end_seconds)
    {
        if (!std::isfinite(*end_seconds) || *end_seconds <= 0.0)
        {
            return std::unexpected{nori::audio::error_code::invalid_argument};
        }
        const std::uint64_t end{static_cast<std::uint64_t>(std::llround(*end_seconds * rate))};
        if (end == 0 || end > frame_count)
        {
            return std::unexpected{nori::audio::error_code::invalid_argument};
        }
        range.end = end;
    }

    if (range.start || range.end)
    {
        const std::uint64_t effective_start{range.start.value_or(0)};
        const std::uint64_t effective_end{range.end.value_or(frame_count)};
        if (effective_start >= effective_end)
        {
            return std::unexpected{nori::audio::error_code::invalid_argument};
        }
    }

    return range;
}

void sync_backend_running(ma_sound& sound, bool& backend_running, bool should_run)
{
    if (should_run && !backend_running)
    {
        ma_sound_start(&sound);
        backend_running = true;
    }
    else if (!should_run && backend_running)
    {
        ma_sound_stop(&sound);
        backend_running = false;
    }
}
} // namespace

namespace nori::audio
{
result<void> context::play_one_shot(sound_handle sound, one_shot_desc desc)
{
    reap_finished_one_shots();

    const auto validated{validate_playback(sound, desc.bus, desc.volume, desc.pitch, desc.pan, desc.spatial)};
    if (!validated)
    {
        return std::unexpected{validated.error()};
    }

    const bool start_immediately{!is_bus_hierarchy_paused(desc.bus)};
    auto instance{create_voice_instance(*validated, voice_instance_desc{.bus = desc.bus, .looping = false, .start_immediately = start_immediately, .loop_start_frame = std::nullopt, .loop_end_frame = std::nullopt})};
    if (!instance)
    {
        return std::unexpected{instance.error()};
    }

    one_shots_.push_back(one_shot_entry{
        .sound = validated->sound,
        .instance = std::move(*instance),
        .bus = desc.bus,
        .backend_running = start_immediately
    });
    return {};
}

result<voice_handle> context::play(sound_handle sound, voice_desc desc)
{
    reap_finished_one_shots();
    reap_finished_fade_outs();

    const auto validated{validate_playback(sound, desc.bus, desc.volume, desc.pitch, desc.pan, desc.spatial)};
    if (!validated)
    {
        return std::unexpected{validated.error()};
    }

    const auto loop_frames{resolve_loop_frames(desc.loop_start_seconds, desc.loop_end_seconds, validated->sound->sample_rate, validated->sound->frame_count)};
    if (!loop_frames)
    {
        return std::unexpected{loop_frames.error()};
    }

    const bool start_immediately{!desc.paused && !is_bus_hierarchy_paused(desc.bus)};
    auto instance{create_voice_instance(*validated, voice_instance_desc{.bus = desc.bus, .looping = desc.looping, .start_immediately = start_immediately, .loop_start_frame = loop_frames->start, .loop_end_frame = loop_frames->end})};
    if (!instance)
    {
        return std::unexpected{instance.error()};
    }

    voice_entry entry{
        .sound = validated->sound,
        .instance = std::move(*instance),
        .bus = desc.bus,
        .volume = validated->volume,
        .fading = false,
        .fade_out_stopping = false,
        .looping = desc.looping,
        .paused = desc.paused,
        .stopped = false,
        .backend_running = start_immediately,
        .spatialized = validated->spatial.has_value()
    };
    return voices_.emplace(std::move(entry));
}

void context::destroy(voice_handle handle)
{
    if (voices_.contains(handle))
    {
        voices_.erase(handle);
    }
}

void context::pause(voice_handle handle)
{
    assert(voices_.contains(handle));

    voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry))
    {
        return;
    }

    entry.paused = true;
    sync_backend_running(entry.instance->sound, entry.backend_running, false);
}

void context::resume(voice_handle handle)
{
    assert(voices_.contains(handle));

    voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry))
    {
        return;
    }

    entry.paused = false;
    sync_backend_running(entry.instance->sound, entry.backend_running, !is_bus_hierarchy_paused(entry.bus));
}

void context::stop(voice_handle handle)
{
    assert(voices_.contains(handle));
    reset_voice_entry(voices_[handle]);
}

void context::exit_loop(voice_handle handle)
{
    assert(voices_.contains(handle));

    voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry) || !entry.looping)
    {
        return;
    }

    ma_sound_set_looping(&entry.instance->sound, MA_FALSE);
    entry.looping = false;
}

void context::seek(voice_handle handle, double seconds)
{
    assert(voices_.contains(handle));

    voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry) || !entry.sound)
    {
        return;
    }

    const std::uint64_t raw_frame{static_cast<std::uint64_t>(std::llround(seconds * static_cast<double>(entry.sound->sample_rate)))};
    const std::uint64_t clamped_frame{std::min<std::uint64_t>(raw_frame, entry.sound->frame_count)};
    ma_sound_seek_to_pcm_frame(&entry.instance->sound, clamped_frame);
}

bool context::is_playing(voice_handle handle) const
{
    assert(voices_.contains(handle));

    const voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry))
    {
        return false;
    }

    return !entry.paused && !is_bus_hierarchy_paused(entry.bus);
}

bool context::is_paused(voice_handle handle) const
{
    assert(voices_.contains(handle));

    const voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry))
    {
        return false;
    }

    return entry.paused;
}

bool context::is_finished(voice_handle handle) const
{
    assert(voices_.contains(handle));

    return is_voice_backend_finished(voices_[handle]);
}

double context::playback_position_seconds(voice_handle handle) const
{
    assert(voices_.contains(handle));

    const voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry) || !entry.sound)
    {
        return 0.0;
    }

    ma_uint64 cursor{0};
    if (ma_sound_get_cursor_in_pcm_frames(&entry.instance->sound, &cursor) != MA_SUCCESS)
    {
        return 0.0;
    }

    const std::uint64_t frame{std::min<std::uint64_t>(cursor, entry.sound->frame_count)};
    return static_cast<double>(frame) / static_cast<double>(entry.sound->sample_rate);
}

bool context::is_spatialized(voice_handle handle) const
{
    assert(voices_.contains(handle));

    return voices_[handle].spatialized;
}

void context::set_volume(voice_handle handle, float volume)
{
    assert(voices_.contains(handle));

    voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry))
    {
        return;
    }

    entry.fade_out_stopping = false;
    ma_sound_reset_stop_time(&entry.instance->sound);
    ma_sound_set_fade_in_pcm_frames(&entry.instance->sound, volume, volume, 0);
    entry.volume = volume;
    entry.fading = false;
}

void context::set_pitch(voice_handle handle, float pitch)
{
    assert(voices_.contains(handle));
    voice_entry& entry{voices_[handle]};
    if (!is_voice_backend_finished(entry))
    {
        ma_sound_set_pitch(&entry.instance->sound, pitch);
    }
}

void context::set_pan(voice_handle handle, float pan)
{
    assert(voices_.contains(handle));
    voice_entry& entry{voices_[handle]};
    if (!entry.spatialized && !is_voice_backend_finished(entry))
    {
        ma_sound_set_pan(&entry.instance->sound, pan);
    }
}

void context::fade_volume(voice_handle handle, float target_volume, float duration_seconds)
{
    assert(voices_.contains(handle));

    voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry))
    {
        return;
    }

    entry.fade_out_stopping = false;
    ma_sound_reset_stop_time(&entry.instance->sound);

    const ma_uint64 fade_frames{duration_to_frames(duration_seconds, ma_engine_get_sample_rate(engine_.get()))};
    if (fade_frames == 0)
    {
        ma_sound_set_fade_in_pcm_frames(&entry.instance->sound, target_volume, target_volume, 0);
        entry.volume = target_volume;
        entry.fading = false;
        return;
    }

    const float begin_volume{entry.fading ? -1.0f : entry.volume};
    ma_sound_set_fade_in_pcm_frames(&entry.instance->sound, begin_volume, target_volume, fade_frames);
    entry.volume = target_volume;
    entry.fading = true;
}

void context::fade_out_and_stop(voice_handle handle, float duration_seconds)
{
    assert(voices_.contains(handle));

    voice_entry& entry{voices_[handle]};
    if (is_voice_backend_finished(entry))
    {
        return;
    }

    const ma_uint64 fade_frames{duration_to_frames(duration_seconds, ma_engine_get_sample_rate(engine_.get()))};
    if (fade_frames == 0 || !entry.backend_running)
    {
        stop(handle);
        return;
    }

    const float begin_volume{entry.fading ? -1.0f : entry.volume};
    const ma_uint64 now{ma_engine_get_time_in_pcm_frames(engine_.get())};
    ma_sound_set_fade_in_pcm_frames(&entry.instance->sound, begin_volume, 0.0f, fade_frames);
    ma_sound_set_stop_time_in_pcm_frames(&entry.instance->sound, now + fade_frames);
    entry.volume = 0.0f;
    entry.fading = true;
    entry.fade_out_stopping = true;
}

context::voice_instance::voice_instance() :
    buffer{},
    decoder{},
    sound{},
    sound_initialized{false}
{
}

context::voice_instance::~voice_instance()
{
    if (sound_initialized)
    {
        ma_sound_uninit(&sound);
    }
    if (buffer)
    {
        ma_audio_buffer_ref_uninit(buffer.get());
    }
    if (decoder)
    {
        ma_decoder_uninit(decoder.get());
    }
}

void context::reset_voice_entry(voice_entry& entry)
{
    entry.instance.reset();
    entry.sound.reset();
    entry.bus = {};
    entry.volume = 0.0f;
    entry.fading = false;
    entry.fade_out_stopping = false;
    entry.looping = false;
    entry.paused = false;
    entry.stopped = true;
    entry.backend_running = false;
}

bool context::is_voice_backend_finished(const voice_entry& entry) const
{
    if (entry.stopped || !entry.instance || ma_sound_at_end(&entry.instance->sound) != MA_FALSE)
    {
        return true;
    }
    return entry.fade_out_stopping && entry.backend_running && ma_sound_is_playing(&entry.instance->sound) == MA_FALSE;
}

void context::sync_pause_states()
{
    for (auto& [_, entry] : voices_)
    {
        if (is_voice_backend_finished(entry))
        {
            continue;
        }
        sync_backend_running(entry.instance->sound, entry.backend_running, !entry.paused && !is_bus_hierarchy_paused(entry.bus));
    }

    for (one_shot_entry& entry : one_shots_)
    {
        if (!entry.instance || ma_sound_at_end(&entry.instance->sound) != MA_FALSE)
        {
            continue;
        }
        sync_backend_running(entry.instance->sound, entry.backend_running, !is_bus_hierarchy_paused(entry.bus));
    }
}

void context::reap_finished_one_shots()
{
    erase_one_shots([](const one_shot_entry& entry)
    {
        return entry.instance && ma_sound_at_end(&entry.instance->sound) != MA_FALSE;
    });
}

void context::reap_finished_fade_outs()
{
    for (auto& [_, entry] : voices_)
    {
        if (!entry.fade_out_stopping || !entry.backend_running || !entry.instance || ma_sound_is_playing(&entry.instance->sound) != MA_FALSE)
        {
            continue;
        }
        reset_voice_entry(entry);
    }
}

result<context::validated_playback> context::validate_playback(sound_handle sound, bus_handle bus, std::optional<float> volume, std::optional<float> pitch, float pan, const std::optional<spatial_desc>& spatial) const
{
    if (!sounds_.contains(sound))
    {
        return std::unexpected{error_code::invalid_argument};
    }
    if (bus && !buses_.contains(bus))
    {
        return std::unexpected{error_code::invalid_argument};
    }

    const float initial_volume{volume.value_or(1.0f)};
    const float initial_pitch{pitch.value_or(1.0f)};
    if (!is_valid_volume(initial_volume) || !is_valid_pitch(initial_pitch) || !is_valid_pan(pan))
    {
        return std::unexpected{error_code::invalid_argument};
    }

    std::optional<validated_spatial> resolved_spatial;
    if (spatial)
    {
        if (pan != 0.0f)
        {
            return std::unexpected{error_code::invalid_argument};
        }
        const auto validated_sp{validate_spatial(*spatial)};
        if (!validated_sp)
        {
            return std::unexpected{validated_sp.error()};
        }
        resolved_spatial = *validated_sp;
    }

    return validated_playback{
        .sound = sounds_[sound],
        .volume = initial_volume,
        .pitch = initial_pitch,
        .pan = pan,
        .spatial = resolved_spatial
    };
}

result<std::unique_ptr<context::voice_instance>> context::create_voice_instance(const validated_playback& playback, const voice_instance_desc& desc)
{
    const sound_data& data{*playback.sound};
    std::unique_ptr<voice_instance> instance{std::make_unique<voice_instance>()};
    ma_data_source* data_source{nullptr};

    switch (data.type)
    {
    case sound_source_type::pcm:
    {
        std::unique_ptr<ma_audio_buffer_ref> buffer{std::make_unique<ma_audio_buffer_ref>()};
        if (ma_audio_buffer_ref_init(to_ma_format(data.format), data.channels, data.bytes.data(), data.frame_count, buffer.get()) != MA_SUCCESS)
        {
            return std::unexpected{error_code::playback_failed};
        }
        // ma_audio_buffer_ref_init leaves sampleRate at 0; assign it so resampling and cursor timing are accurate
        buffer->sampleRate = data.sample_rate;
        data_source = buffer.get();
        instance->buffer = std::move(buffer);
        break;
    }
    case sound_source_type::memory_stream:
    {
        std::unique_ptr<ma_decoder> decoder{std::make_unique<ma_decoder>()};
        ma_decoder_config config{ma_decoder_config_init(ma_format_f32, 0, 0)};
        config.encodingFormat = data.stream_encoding;
        if (ma_decoder_init_memory(data.bytes.data(), data.bytes.size(), &config, decoder.get()) != MA_SUCCESS)
        {
            return std::unexpected{error_code::playback_failed};
        }
        data_source = decoder.get();
        instance->decoder = std::move(decoder);
        break;
    }
    default:
        return std::unexpected{error_code::playback_failed};
    }

    ma_uint32 flags{0};
    if (!playback.spatial)
    {
        flags |= MA_SOUND_FLAG_NO_SPATIALIZATION;
    }
    if (desc.looping)
    {
        flags |= MA_SOUND_FLAG_LOOPING;
    }
    ma_sound_group* const parent_group{desc.bus ? buses_[desc.bus].group.get() : nullptr};
    if (ma_sound_init_from_data_source(engine_.get(), data_source, flags, parent_group, &instance->sound) != MA_SUCCESS)
    {
        return std::unexpected{error_code::playback_failed};
    }
    instance->sound_initialized = true;

    if (desc.loop_start_frame || desc.loop_end_frame)
    {
        if (ma_data_source_set_loop_point_in_pcm_frames(data_source, desc.loop_start_frame.value_or(0), desc.loop_end_frame.value_or(~ma_uint64{0})) != MA_SUCCESS)
        {
            return std::unexpected{error_code::playback_failed};
        }
    }

    // Keep engineNode.volume at 1.0 and drive voice gain through the fader so immediate fades ramp from the exact initial volume
    ma_fader_set_fade_ex(&instance->sound.engineNode.fader, playback.volume, playback.volume, 0, 0);
    ma_sound_set_pitch(&instance->sound, playback.pitch);
    if (playback.spatial)
    {
        apply_spatial_settings(instance->sound, *playback.spatial);
    }
    else
    {
        ma_sound_set_pan(&instance->sound, playback.pan);
    }

    if (desc.start_immediately && ma_sound_start(&instance->sound) != MA_SUCCESS)
    {
        return std::unexpected{error_code::playback_failed};
    }

    return instance;
}
} // namespace nori::audio
