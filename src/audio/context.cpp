#include <array>
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include <nori/resource/audio.hpp>

#include "context.hpp"
#include "limits.hpp"
#include "pcm_decode.hpp"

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

bool is_valid_audio_view(nori::resource::audio_view audio, nori::audio::sound_load_mode mode)
{
    return (mode == nori::audio::sound_load_mode::decode || mode == nori::audio::sound_load_mode::stream) &&
        audio.channels > 0 &&
        audio.channels <= nori::resource::max_audio_channels &&
        audio.sample_rate >= nori::resource::min_audio_sample_rate &&
        audio.sample_rate <= nori::resource::max_audio_sample_rate &&
        audio.frame_count > 0 &&
        !audio.data.empty() &&
        audio.data.size() <= nori::audio::max_sound_data_bytes;
}
} // namespace

namespace nori::audio
{
context::~context()
{
    assert(voices_.empty());
    assert(buses_.empty());
    assert(sounds_.empty());

    one_shots_.clear();
    ma_engine_uninit(engine_.get());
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

unique_sound_handle context::create_sound(resource::audio_view audio, sound_load_mode mode)
{
    if (!is_valid_audio_view(audio, mode))
    {
        return {};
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
        return {};
    }
}

void context::destroy(sound_handle handle)
{
    assert(sounds_.contains(handle));
    sounds_.erase(handle);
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

unique_sound_handle context::create_pcm_sound(resource::audio_view audio)
{
    const sample_format fmt{audio.format == resource::audio_format::pcm_s16 ? sample_format::pcm_s16 : sample_format::pcm_f32};
    const std::uint64_t block_align{static_cast<std::uint64_t>(audio.channels) * bytes_per_sample(fmt)};
    if (audio.frame_count > max_sound_data_bytes / block_align || audio.frame_count * block_align != audio.data.size())
    {
        return {};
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
    return unique_sound_handle{sounds_.emplace(std::move(data)), {this}};
}

unique_sound_handle context::create_encoded_sound(resource::audio_view audio, sound_load_mode mode, ma_encoding_format encoding)
{
    ma_decoder_config config{ma_decoder_config_init(ma_format_f32, 0, 0)};
    config.encodingFormat = encoding;
    ma_decoder decoder{};
    if (ma_decoder_init_memory(audio.data.data(), audio.data.size(), &config, &decoder) != MA_SUCCESS)
    {
        return {};
    }
    const decoder_guard guard{decoder};

    if (decoder.outputChannels != audio.channels || decoder.outputSampleRate != audio.sample_rate)
    {
        return {};
    }

    if (mode == sound_load_mode::decode)
    {
        std::array<float, pcm_chunk_frames * resource::max_audio_channels> scratch{};
        auto decoded{decode_pcm(decoder, std::as_writable_bytes(std::span{scratch}), max_sound_data_bytes)};
        if (!decoded)
        {
            return {};
        }
        std::shared_ptr<const sound_data> data{std::make_shared<sound_data>(sound_data{
            .type = sound_source_type::pcm,
            .format = sample_format::pcm_f32,
            .sample_rate = audio.sample_rate,
            .channels = audio.channels,
            .stream_encoding = ma_encoding_format_unknown,
            .frame_count = decoded->frame_count,
            .bytes = std::move(decoded->data)
        })};
        return unique_sound_handle{sounds_.emplace(std::move(data)), {this}};
    }

    ma_uint64 length{0};
    if (ma_decoder_get_length_in_pcm_frames(&decoder, &length) != MA_SUCCESS || length == 0)
    {
        return {};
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
    return unique_sound_handle{sounds_.emplace(std::move(data)), {this}};
}
} // namespace nori::audio
