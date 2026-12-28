#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <utility>

#include <nori/core/endian.hpp>
#include <nori/resource/audio.hpp>
#include <nori/resource/image.hpp>
#include <nori/resource/value.hpp>

namespace nori::resource::codec
{
struct file_header
{
    std::uint32_t magic;
    std::uint32_t version;
    std::uint32_t property_count;
    std::uint32_t name_count;
    std::uint64_t property_table_offset;
    std::uint64_t name_table_offset;
    std::uint64_t name_table_size;
    std::uint64_t data_pool_offset;
    std::uint64_t data_pool_size;
};

struct image_header
{
    image_format format;
    std::uint32_t width;
    std::uint32_t height;
    std::uint32_t mip_levels;
};

struct audio_header
{
    audio_format format;
    std::uint32_t sample_rate;
    std::uint16_t channels;
    std::uint64_t frame_count;
};

enum class compression_type : std::uint8_t
{
    none,
    zstd
};

static_assert(std::numeric_limits<float>::is_iec559);

constexpr std::uint32_t file_magic{0x69726F6E}; // "nori"
constexpr std::uint32_t file_version{1};
constexpr std::uint64_t file_header_size{56};
constexpr std::size_t image_header_size{sizeof(std::uint8_t) + 3 * sizeof(std::uint32_t)};
constexpr std::size_t audio_header_size{sizeof(std::uint8_t) + sizeof(std::uint32_t) + sizeof(std::uint16_t) + sizeof(std::uint64_t)};
constexpr std::size_t compression_threshold{128};
constexpr int zstd_compression_level{3};

template <std::unsigned_integral T>
constexpr void encode_scalar(std::span<std::byte>& bytes, T value)
{
    const T encoded{core::to_endian(value, std::endian::little)};
    std::ranges::copy(std::bit_cast<std::array<std::byte, sizeof(T)>>(encoded), bytes.begin());
    bytes = bytes.subspan(sizeof(T));
}

template <typename Buffer, std::unsigned_integral T>
requires std::constructible_from<std::span<std::byte>, Buffer&>
constexpr void encode_scalar(Buffer& buffer, T value)
{
    std::span<std::byte> bytes{buffer};
    encode_scalar(bytes, value);
}

template <std::unsigned_integral T>
constexpr T decode_scalar(std::span<const std::byte>& bytes)
{
    std::array<std::byte, sizeof(T)> buffer{};
    std::ranges::copy(bytes.first(sizeof(T)), buffer.begin());
    bytes = bytes.subspan(sizeof(T));
    return core::to_endian(std::bit_cast<T>(buffer), std::endian::little);
}

constexpr void encode_file_header(std::span<std::byte> bytes, const file_header& header)
{
    encode_scalar(bytes, header.magic);
    encode_scalar(bytes, header.version);
    encode_scalar(bytes, header.property_count);
    encode_scalar(bytes, header.name_count);
    encode_scalar(bytes, header.property_table_offset);
    encode_scalar(bytes, header.name_table_offset);
    encode_scalar(bytes, header.name_table_size);
    encode_scalar(bytes, header.data_pool_offset);
    encode_scalar(bytes, header.data_pool_size);
}

constexpr file_header decode_file_header(std::span<const std::byte> bytes)
{
    return file_header{
        .magic = decode_scalar<std::uint32_t>(bytes),
        .version = decode_scalar<std::uint32_t>(bytes),
        .property_count = decode_scalar<std::uint32_t>(bytes),
        .name_count = decode_scalar<std::uint32_t>(bytes),
        .property_table_offset = decode_scalar<std::uint64_t>(bytes),
        .name_table_offset = decode_scalar<std::uint64_t>(bytes),
        .name_table_size = decode_scalar<std::uint64_t>(bytes),
        .data_pool_offset = decode_scalar<std::uint64_t>(bytes),
        .data_pool_size = decode_scalar<std::uint64_t>(bytes),
    };
}

constexpr void encode_image_header(std::span<std::byte> bytes, const image_header& header)
{
    encode_scalar(bytes, std::to_underlying(header.format));
    encode_scalar(bytes, header.width);
    encode_scalar(bytes, header.height);
    encode_scalar(bytes, header.mip_levels);
}

constexpr image_header decode_image_header(std::span<const std::byte> bytes)
{
    return image_header{
        .format = image_format{decode_scalar<std::uint8_t>(bytes)},
        .width = decode_scalar<std::uint32_t>(bytes),
        .height = decode_scalar<std::uint32_t>(bytes),
        .mip_levels = decode_scalar<std::uint32_t>(bytes),
    };
}

constexpr void encode_audio_header(std::span<std::byte> bytes, const audio_header& header)
{
    encode_scalar(bytes, std::to_underlying(header.format));
    encode_scalar(bytes, header.sample_rate);
    encode_scalar(bytes, header.channels);
    encode_scalar(bytes, header.frame_count);
}

constexpr audio_header decode_audio_header(std::span<const std::byte> bytes)
{
    return audio_header{
        .format = audio_format{decode_scalar<std::uint8_t>(bytes)},
        .sample_rate = decode_scalar<std::uint32_t>(bytes),
        .channels = decode_scalar<std::uint16_t>(bytes),
        .frame_count = decode_scalar<std::uint64_t>(bytes),
    };
}

constexpr std::uint32_t canonical_float_bits(std::uint32_t bits)
{
    if ((bits & 0x7FFFFFFFu) == 0)
    {
        return 0;
    }
    if ((bits & 0x7F800000u) == 0x7F800000u && (bits & 0x007FFFFFu) != 0)
    {
        return 0x7FC00000u;
    }
    return bits;
}

constexpr bool is_data_pool_type(property_type tag)
{
    return tag == property_type::string || tag == property_type::image || tag == property_type::binary || tag == property_type::audio;
}

constexpr bool is_pcm_audio_format(audio_format format)
{
    return format == audio_format::pcm_s16 || format == audio_format::pcm_f32;
}

constexpr std::optional<std::uint64_t> audio_pcm_data_size(audio_format format, std::uint16_t channels, std::uint64_t frame_count)
{
    if (channels == 0 || channels > max_audio_channels || frame_count == 0)
    {
        return std::nullopt;
    }

    std::uint64_t bytes_per_sample{0};
    switch (format)
    {
    case audio_format::pcm_s16:
    {
        bytes_per_sample = 2;
        break;
    }
    case audio_format::pcm_f32:
    {
        bytes_per_sample = 4;
        break;
    }
    default:
        return std::nullopt;
    }

    const std::uint64_t block_align{static_cast<std::uint64_t>(channels) * bytes_per_sample};
    if (frame_count > max_audio_payload_bytes / block_align)
    {
        return std::nullopt;
    }

    const std::uint64_t payload_size{frame_count * block_align};
    if (payload_size > std::numeric_limits<std::uint64_t>::max() - audio_header_size)
    {
        return std::nullopt;
    }
    return payload_size;
}

constexpr bool is_valid_audio_header(const audio_header& header)
{
    return header.format <= audio_format::flac &&
        header.sample_rate >= min_audio_sample_rate &&
        header.sample_rate <= max_audio_sample_rate &&
        header.channels > 0 &&
        header.channels <= max_audio_channels &&
        header.frame_count > 0;
}

constexpr std::optional<std::uint64_t> image_data_size(image_format format, std::uint32_t width, std::uint32_t height, std::uint32_t mip_levels)
{
    if (format > image_format::bc7_unorm_srgb || width == 0 || height == 0 || mip_levels == 0 || mip_levels > static_cast<std::uint32_t>(std::bit_width(std::max(width, height))))
    {
        return std::nullopt;
    }

    std::uint64_t expected{0};
    for (std::uint32_t level{0}; level < mip_levels; ++level)
    {
        const std::uint64_t columns{format == image_format::rgba8_unorm ? width : (width - 1) / 4 + 1};
        const std::uint64_t rows{format == image_format::rgba8_unorm ? height : (height - 1) / 4 + 1};
        const std::uint64_t unit_size{format == image_format::rgba8_unorm ? 4u : 16u};
        if (columns * rows > (std::numeric_limits<std::uint64_t>::max() - expected) / unit_size)
        {
            return std::nullopt;
        }

        expected += columns * rows * unit_size;
        width = std::max(1u, width / 2);
        height = std::max(1u, height / 2);
    }
    if (expected > std::numeric_limits<std::uint64_t>::max() - image_header_size)
    {
        return std::nullopt;
    }
    return expected;
}
} // namespace nori::resource::codec
