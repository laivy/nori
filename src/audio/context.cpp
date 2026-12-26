#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include <nori/resource/audio.hpp>

#include "context.hpp"
#include "limits.hpp"

namespace
{
class decoder_guard
{
public:
    explicit decoder_guard(ma_decoder& decoder) :
        decoder_{decoder}
    {
    }

    ~decoder_guard()
    {
        ma_decoder_uninit(&decoder_);
    }

    decoder_guard(const decoder_guard&) = delete;
    decoder_guard(decoder_guard&&) = delete;
    decoder_guard& operator=(const decoder_guard&) = delete;
    decoder_guard& operator=(decoder_guard&&) = delete;

private:
    ma_decoder& decoder_;
};

bool is_device_unavailable(ma_result res)
{
    switch (res)
    {
    case MA_NO_BACKEND:
    case MA_NO_DEVICE:
    case MA_DEVICE_TYPE_NOT_SUPPORTED:
    case MA_FAILED_TO_INIT_BACKEND:
    case MA_FAILED_TO_OPEN_BACKEND_DEVICE:
    case MA_FAILED_TO_START_BACKEND_DEVICE:
    case MA_UNAVAILABLE:
    {
        return true;
    }
    default:
        return false;
    }
}

nori::audio::result<void> validate_audio_view(nori::resource::audio_view audio, nori::audio::sound_load_mode mode)
{
    if (mode != nori::audio::sound_load_mode::decode && mode != nori::audio::sound_load_mode::stream)
    {
        return std::unexpected{nori::audio::error_code::invalid_argument};
    }
    if (audio.channels == 0)
    {
        return std::unexpected{nori::audio::error_code::invalid_argument};
    }
    if (audio.channels > nori::resource::max_audio_channels)
    {
        return std::unexpected{nori::audio::error_code::unsupported};
    }
    if (audio.sample_rate < nori::resource::min_audio_sample_rate || audio.sample_rate > nori::resource::max_audio_sample_rate)
    {
        return std::unexpected{nori::audio::error_code::invalid_argument};
    }
    if (audio.frame_count == 0 || audio.data.empty() || audio.data.size() > nori::audio::max_sound_data_bytes)
    {
        return std::unexpected{nori::audio::error_code::invalid_argument};
    }
    return {};
}

nori::audio::result<std::pair<std::vector<std::byte>, std::uint64_t>> decode_all_pcm_f32(ma_decoder& decoder, std::uint16_t channels)
{
    constexpr std::uint64_t chunk_frames{4096};
    const std::size_t frame_bytes{static_cast<std::size_t>(channels) * sizeof(float)};
    std::array<float, chunk_frames * nori::resource::max_audio_channels> scratch{};
    std::vector<std::byte> pcm;
    std::uint64_t total_frames{0};

    while (true)
    {
        ma_uint64 frames_read{0};
        const ma_result res{ma_decoder_read_pcm_frames(&decoder, scratch.data(), chunk_frames, &frames_read)};
        if (frames_read > 0)
        {
            const std::size_t chunk_bytes{static_cast<std::size_t>(frames_read) * frame_bytes};
            if (chunk_bytes > nori::audio::max_sound_data_bytes - pcm.size())
            {
                return std::unexpected{nori::audio::error_code::invalid_audio_data};
            }
            const std::size_t offset{pcm.size()};
            pcm.resize(offset + chunk_bytes);
            std::memcpy(pcm.data() + offset, scratch.data(), chunk_bytes);
            total_frames += frames_read;
        }
        if (res == MA_AT_END || frames_read == 0)
        {
            break;
        }
        if (res != MA_SUCCESS)
        {
            return std::unexpected{nori::audio::error_code::invalid_audio_data};
        }
    }

    if (total_frames == 0)
    {
        return std::unexpected{nori::audio::error_code::invalid_audio_data};
    }

    return std::pair{std::move(pcm), total_frames};
}
} // namespace

namespace nori::audio
{
context::~context()
{
    one_shots_.clear();
    voices_.clear();

    std::vector<std::pair<bus_handle, std::uint32_t>> ordered_buses;
    ordered_buses.reserve(buses_.size());
    for (const auto& [handle, _] : buses_)
    {
        ordered_buses.emplace_back(handle, bus_depth(handle));
    }
    std::ranges::sort(ordered_buses, [](const auto& lhs, const auto& rhs)
    {
        return lhs.second > rhs.second;
    });
    for (const auto& [handle, _] : ordered_buses)
    {
        ma_sound_group_uninit(buses_[handle].group.get());
    }
    buses_.clear();

    if (engine_)
    {
        ma_engine_uninit(engine_.get());
        engine_.reset();
    }
}

result<std::unique_ptr<context>> context::create()
{
    std::unique_ptr<ma_engine> engine{std::make_unique<ma_engine>()};
    const ma_engine_config config{ma_engine_config_init()};
    if (const ma_result res{ma_engine_init(&config, engine.get())}; res != MA_SUCCESS)
    {
        if (is_device_unavailable(res))
        {
            return std::unexpected{error_code::device_unavailable};
        }
        return std::unexpected{error_code::backend_initialization_failed};
    }

    return std::unique_ptr<context>{new context{std::move(engine)}};
}

void context::update()
{
    reap_finished_one_shots();
    reap_finished_fade_outs();
}

float context::master_volume() const
{
    return master_volume_;
}

void context::set_master_volume(float volume)
{
    assert(is_valid_volume(volume));
    master_volume_ = volume;
    if (!master_muted_)
    {
        ma_engine_set_volume(engine_.get(), master_volume_);
    }
}

bool context::is_master_muted() const
{
    return master_muted_;
}

void context::set_master_muted(bool muted)
{
    master_muted_ = muted;
    ma_engine_set_volume(engine_.get(), master_muted_ ? 0.0f : master_volume_);
}

result<sound_handle> context::create_sound(resource::audio_view audio, sound_load_mode mode)
{
    if (const result<void> valid{validate_audio_view(audio, mode)}; !valid)
    {
        return std::unexpected{valid.error()};
    }

    switch (audio.format)
    {
    case resource::audio_format::pcm_s16:
    case resource::audio_format::pcm_f32:
    {
        return create_pcm_sound(audio);
    }
    case resource::audio_format::mp3:
    {
        return create_encoded_sound(audio, mode, ma_encoding_format_mp3);
    }
    case resource::audio_format::flac:
    {
        return create_encoded_sound(audio, mode, ma_encoding_format_flac);
    }
    default:
        return std::unexpected{error_code::invalid_argument};
    }
}

void context::destroy(sound_handle handle)
{
    if (sounds_.contains(handle))
    {
        sounds_.erase(handle);
    }
}

sound_info context::info(sound_handle handle) const
{
    assert(sounds_.contains(handle));
    const sound_data& data{*sounds_[handle]};
    return sound_info{
        .format = data.format,
        .sample_rate = data.sample_rate,
        .channels = data.channels,
        .frame_count = data.frame_count,
        .duration_seconds = static_cast<double>(data.frame_count) / static_cast<double>(data.sample_rate)
    };
}

context::context(std::unique_ptr<ma_engine> engine) :
    engine_{std::move(engine)},
    master_volume_{1.0f},
    master_muted_{false}
{
    set_listener({});
}

bool context::is_valid_volume(float value)
{
    return std::isfinite(value) && value >= 0.0f;
}

result<sound_handle> context::create_pcm_sound(resource::audio_view audio)
{
    const sample_format fmt{audio.format == resource::audio_format::pcm_s16 ? sample_format::pcm_s16 : sample_format::pcm_f32};
    const std::uint64_t block_align{static_cast<std::uint64_t>(audio.channels) * bytes_per_sample(fmt)};
    if (audio.frame_count > max_sound_data_bytes / block_align || audio.frame_count * block_align != audio.data.size())
    {
        return std::unexpected{error_code::invalid_argument};
    }
    std::vector<std::byte> pcm(audio.data.begin(), audio.data.end());
    std::shared_ptr<const sound_data> data{std::make_shared<sound_data>(sound_data{
        .type = sound_source_type::pcm,
        .format = fmt,
        .sample_rate = audio.sample_rate,
        .channels = audio.channels,
        .stream_encoding = ma_encoding_format_unknown,
        .frame_count = audio.frame_count,
        .bytes = std::move(pcm)
    })};
    return sounds_.emplace(std::move(data));
}

result<sound_handle> context::create_encoded_sound(resource::audio_view audio, sound_load_mode mode, ma_encoding_format encoding)
{
    ma_decoder_config config{ma_decoder_config_init(ma_format_f32, 0, 0)};
    config.encodingFormat = encoding;
    ma_decoder decoder{};
    if (ma_decoder_init_memory(audio.data.data(), audio.data.size(), &config, &decoder) != MA_SUCCESS)
    {
        return std::unexpected{error_code::invalid_audio_data};
    }
    const decoder_guard guard{decoder};

    if (decoder.outputChannels != audio.channels || decoder.outputSampleRate != audio.sample_rate)
    {
        return std::unexpected{error_code::invalid_audio_data};
    }

    if (mode == sound_load_mode::decode)
    {
        auto decoded{decode_all_pcm_f32(decoder, audio.channels)};
        if (!decoded)
        {
            return std::unexpected{decoded.error()};
        }
        std::shared_ptr<const sound_data> data{std::make_shared<sound_data>(sound_data{
            .type = sound_source_type::pcm,
            .format = sample_format::pcm_f32,
            .sample_rate = audio.sample_rate,
            .channels = audio.channels,
            .stream_encoding = ma_encoding_format_unknown,
            .frame_count = decoded->second,
            .bytes = std::move(decoded->first)
        })};
        return sounds_.emplace(std::move(data));
    }

    ma_uint64 length{0};
    if (ma_decoder_get_length_in_pcm_frames(&decoder, &length) != MA_SUCCESS || length == 0)
    {
        return std::unexpected{error_code::invalid_audio_data};
    }
    std::vector<std::byte> encoded(audio.data.begin(), audio.data.end());
    std::shared_ptr<const sound_data> data{std::make_shared<sound_data>(sound_data{
        .type = sound_source_type::memory_stream,
        .format = sample_format::pcm_f32,
        .sample_rate = audio.sample_rate,
        .channels = audio.channels,
        .stream_encoding = encoding,
        .frame_count = length,
        .bytes = std::move(encoded)
    })};
    return sounds_.emplace(std::move(data));
}
} // namespace nori::audio
