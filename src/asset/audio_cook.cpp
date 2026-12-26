#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <miniaudio.h>

#include <nori/asset/cook.hpp>
#include <nori/resource/audio.hpp>

#include "error.hpp"
#include "file_io.hpp"

namespace
{
constexpr std::size_t max_audio_source_bytes{std::size_t{1} << 31};
constexpr std::array riff_tag{std::byte{'R'}, std::byte{'I'}, std::byte{'F'}, std::byte{'F'}};
constexpr std::array wave_tag{std::byte{'W'}, std::byte{'A'}, std::byte{'V'}, std::byte{'E'}};
constexpr std::array flac_tag{std::byte{'f'}, std::byte{'L'}, std::byte{'a'}, std::byte{'C'}};
constexpr std::array id3_tag{std::byte{'I'}, std::byte{'D'}, std::byte{'3'}};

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

struct audio_probe
{
    nori::resource::audio_format target_format;
    std::uint32_t sample_rate;
    std::uint16_t channels;
    std::uint64_t compressed_frame_count;
    std::optional<std::pair<std::vector<std::byte>, std::uint64_t>> decoded_pcm;
};

std::optional<ma_encoding_format> detect_encoding(std::span<const std::byte> data)
{
    if (data.size() >= 12 && std::ranges::starts_with(data, riff_tag) && std::ranges::starts_with(data.subspan(8), wave_tag))
    {
        return ma_encoding_format_wav;
    }
    if (std::ranges::starts_with(data, flac_tag))
    {
        return ma_encoding_format_flac;
    }
    if (std::ranges::starts_with(data, id3_tag))
    {
        return ma_encoding_format_mp3;
    }
    if (data.size() >= 2 && data[0] == std::byte{0xFF} && (std::to_integer<std::uint8_t>(data[1]) & 0xE0u) == 0xE0u)
    {
        return ma_encoding_format_mp3;
    }
    return std::nullopt;
}

nori::asset::result<void> validate_decoder_format(const ma_decoder& decoder)
{
    if (decoder.outputChannels == 0)
    {
        return nori::asset::fail(nori::asset::error_code::invalid_format, "audio has zero channels");
    }
    if (decoder.outputChannels > nori::resource::max_audio_channels)
    {
        return nori::asset::fail(nori::asset::error_code::unsupported_format, "only mono and stereo audio are supported");
    }
    if (decoder.outputSampleRate == 0)
    {
        return nori::asset::fail(nori::asset::error_code::invalid_format, "audio has zero sample rate");
    }
    if (decoder.outputSampleRate < nori::resource::min_audio_sample_rate || decoder.outputSampleRate > nori::resource::max_audio_sample_rate)
    {
        return nori::asset::fail(nori::asset::error_code::unsupported_format, "audio sample rate is outside supported range (1000..200000 Hz)");
    }
    return {};
}

nori::asset::result<nori::resource::audio_format> resolve_target_format(ma_encoding_format input_encoding, ma_format native_format, std::optional<nori::resource::audio_format> requested)
{
    if (!requested)
    {
        switch (input_encoding)
        {
        case ma_encoding_format_wav:
        {
            return native_format == ma_format_f32 ? nori::resource::audio_format::pcm_f32 : nori::resource::audio_format::pcm_s16;
        }
        case ma_encoding_format_mp3:
        {
            return nori::resource::audio_format::mp3;
        }
        case ma_encoding_format_flac:
        {
            return nori::resource::audio_format::flac;
        }
        default:
            return nori::asset::fail(nori::asset::error_code::unsupported_format, "unsupported audio container");
        }
    }

    switch (*requested)
    {
    case nori::resource::audio_format::pcm_s16:
    case nori::resource::audio_format::pcm_f32:
    {
        return *requested;
    }
    case nori::resource::audio_format::mp3:
    {
        if (input_encoding != ma_encoding_format_mp3)
        {
            return nori::asset::fail(nori::asset::error_code::unsupported_format, "cannot cook non-MP3 audio as mp3");
        }
        return *requested;
    }
    case nori::resource::audio_format::flac:
    {
        if (input_encoding != ma_encoding_format_flac)
        {
            return nori::asset::fail(nori::asset::error_code::unsupported_format, "cannot cook non-FLAC audio as flac");
        }
        return *requested;
    }
    default:
        return nori::asset::fail(nori::asset::error_code::unsupported_format, "unsupported target audio format");
    }
}

nori::asset::result<std::pair<std::vector<std::byte>, std::uint64_t>> decode_all_pcm(ma_decoder& decoder, std::uint16_t channels, std::size_t sample_bytes, bool store_bytes)
{
    constexpr std::uint64_t chunk_frames{4096};
    const std::size_t frame_bytes{static_cast<std::size_t>(channels) * sample_bytes};
    std::vector<std::byte> scratch(static_cast<std::size_t>(chunk_frames) * frame_bytes);
    std::vector<std::byte> pcm;
    std::uint64_t total_frames{0};

    while (true)
    {
        ma_uint64 frames_read{0};
        const ma_result res{ma_decoder_read_pcm_frames(&decoder, scratch.data(), chunk_frames, &frames_read)};
        if (frames_read > 0)
        {
            if (store_bytes)
            {
                const std::size_t chunk_bytes{static_cast<std::size_t>(frames_read) * frame_bytes};
                if (chunk_bytes > nori::resource::max_audio_payload_bytes - pcm.size())
                {
                    return nori::asset::fail(nori::asset::error_code::unsupported_format, "decoded audio exceeds maximum supported byte size");
                }
                pcm.append_range(std::span{scratch}.first(chunk_bytes));
            }
            total_frames += frames_read;
        }
        if (res == MA_AT_END || frames_read == 0)
        {
            break;
        }
        if (res != MA_SUCCESS)
        {
            return nori::asset::fail(nori::asset::error_code::invalid_format, "failed to decode audio frames");
        }
    }

    if (total_frames == 0)
    {
        return nori::asset::fail(nori::asset::error_code::invalid_format, "audio contains no decodable frames");
    }

    return std::pair{std::move(pcm), total_frames};
}

nori::asset::result<audio_probe> probe_audio(std::span<const std::byte> data, ma_encoding_format encoding, std::optional<nori::resource::audio_format> requested_format)
{
    ma_decoder_config probe_config{ma_decoder_config_init(ma_format_unknown, 0, 0)};
    probe_config.encodingFormat = encoding;
    ma_decoder probe_decoder{};
    if (ma_decoder_init_memory(data.data(), data.size(), &probe_config, &probe_decoder) != MA_SUCCESS)
    {
        return nori::asset::fail(nori::asset::error_code::invalid_format, "failed to parse audio container");
    }
    const decoder_guard guard{probe_decoder};
    if (auto res{validate_decoder_format(probe_decoder)}; !res)
    {
        return std::unexpected{std::move(res).error()};
    }

    const ma_format native_format{probe_decoder.outputFormat};
    const std::uint32_t sample_rate{probe_decoder.outputSampleRate};
    const std::uint16_t channels{static_cast<std::uint16_t>(probe_decoder.outputChannels)};

    auto target_format{resolve_target_format(encoding, native_format, requested_format)};
    if (!target_format)
    {
        return std::unexpected{std::move(target_format).error()};
    }

    audio_probe probe{
        .target_format = *target_format,
        .sample_rate = sample_rate,
        .channels = channels,
        .compressed_frame_count = 0,
    };

    if (*target_format == nori::resource::audio_format::mp3 || *target_format == nori::resource::audio_format::flac)
    {
        if (data.size() > nori::resource::max_audio_payload_bytes)
        {
            return nori::asset::fail(nori::asset::error_code::unsupported_format, "encoded audio exceeds maximum supported byte size");
        }

        const std::size_t native_sample_bytes{static_cast<std::size_t>(ma_get_bytes_per_sample(native_format))};
        if (native_sample_bytes == 0)
        {
            return nori::asset::fail(nori::asset::error_code::invalid_format, "failed to determine audio sample size");
        }

        ma_uint64 length{0};
        if (ma_decoder_get_length_in_pcm_frames(&probe_decoder, &length) != MA_SUCCESS || length == 0)
        {
            return nori::asset::fail(nori::asset::error_code::invalid_format, "failed to determine audio frame count");
        }
        if (auto res{decode_all_pcm(probe_decoder, channels, native_sample_bytes, false)}; !res)
        {
            return std::unexpected{std::move(res).error()};
        }
        probe.compressed_frame_count = length;
    }
    else
    {
        const ma_format target_ma_format{*target_format == nori::resource::audio_format::pcm_f32 ? ma_format_f32 : ma_format_s16};
        if (native_format == target_ma_format)
        {
            const std::size_t target_sample_bytes{target_ma_format == ma_format_f32 ? sizeof(float) : sizeof(std::int16_t)};
            auto decoded{decode_all_pcm(probe_decoder, channels, target_sample_bytes, true)};
            if (!decoded)
            {
                return std::unexpected{std::move(decoded).error()};
            }
            probe.decoded_pcm = std::move(*decoded);
        }
    }

    return probe;
}
} // namespace

namespace nori::asset
{
result<resource::audio> cook_audio(const std::filesystem::path& source_path, std::optional<resource::audio_format> format)
{
    auto file_bytes{read_file(source_path)};
    if (!file_bytes)
    {
        return std::unexpected{std::move(file_bytes).error()};
    }
    if (file_bytes->empty())
    {
        return fail(error_code::invalid_format, "audio file is empty");
    }
    if (file_bytes->size() > max_audio_source_bytes)
    {
        return fail(error_code::unsupported_format, "audio file exceeds maximum supported byte size");
    }

    const std::optional<ma_encoding_format> encoding{detect_encoding(*file_bytes)};
    if (!encoding)
    {
        return fail(error_code::unsupported_format, "only WAV, MP3, and FLAC audio files are supported");
    }

    auto probe{probe_audio(*file_bytes, *encoding, format)};
    if (!probe)
    {
        return std::unexpected{std::move(probe).error()};
    }

    if (probe->target_format == resource::audio_format::mp3 || probe->target_format == resource::audio_format::flac)
    {
        return resource::audio{
            .format = probe->target_format,
            .sample_rate = probe->sample_rate,
            .channels = probe->channels,
            .frame_count = probe->compressed_frame_count,
            .data = std::move(*file_bytes)
        };
    }

    if (!probe->decoded_pcm)
    {
        const bool is_f32{probe->target_format == resource::audio_format::pcm_f32};
        ma_decoder_config decode_config{ma_decoder_config_init(is_f32 ? ma_format_f32 : ma_format_s16, 0, 0)};
        decode_config.encodingFormat = *encoding;
        ma_decoder decoder{};
        if (ma_decoder_init_memory(file_bytes->data(), file_bytes->size(), &decode_config, &decoder) != MA_SUCCESS)
        {
            return fail(error_code::invalid_format, "failed to initialize audio decoder");
        }
        const decoder_guard guard{decoder};

        auto decoded{decode_all_pcm(decoder, probe->channels, is_f32 ? sizeof(float) : sizeof(std::int16_t), true)};
        if (!decoded)
        {
            return std::unexpected{std::move(decoded).error()};
        }
        probe->decoded_pcm = std::move(*decoded);
    }

    return resource::audio{
        .format = probe->target_format,
        .sample_rate = probe->sample_rate,
        .channels = probe->channels,
        .frame_count = probe->decoded_pcm->second,
        .data = std::move(probe->decoded_pcm->first)
    };
}
} // namespace nori::asset
