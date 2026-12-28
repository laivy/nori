#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace nori_test
{
inline void append_u16_le(std::vector<std::byte>& out, std::uint16_t value)
{
    const std::array<std::byte, 2> bytes{
        std::byte{static_cast<unsigned char>(value & 0xFFu)},
        std::byte{static_cast<unsigned char>((value >> 8) & 0xFFu)}
    };
    out.insert(out.end(), bytes.begin(), bytes.end());
}

inline void append_u32_le(std::vector<std::byte>& out, std::uint32_t value)
{
    const std::array<std::byte, 4> bytes{
        std::byte{static_cast<unsigned char>(value & 0xFFu)},
        std::byte{static_cast<unsigned char>((value >> 8) & 0xFFu)},
        std::byte{static_cast<unsigned char>((value >> 16) & 0xFFu)},
        std::byte{static_cast<unsigned char>((value >> 24) & 0xFFu)}
    };
    out.insert(out.end(), bytes.begin(), bytes.end());
}

inline void append_tag(std::vector<std::byte>& out, std::string_view tag)
{
    for (const char ch : tag)
    {
        out.push_back(std::byte{static_cast<unsigned char>(ch)});
    }
}

inline void append_chunk(std::vector<std::byte>& out, std::string_view tag, std::span<const std::byte> payload)
{
    append_tag(out, tag);
    append_u32_le(out, static_cast<std::uint32_t>(payload.size()));
    out.insert(out.end(), payload.begin(), payload.end());
    if ((payload.size() & 1u) != 0)
    {
        out.push_back(std::byte{0});
    }
}

inline void patch_riff_size(std::vector<std::byte>& out)
{
    const std::uint32_t riff_size{static_cast<std::uint32_t>(out.size() - 8)};
    out[4] = std::byte{static_cast<unsigned char>(riff_size & 0xFFu)};
    out[5] = std::byte{static_cast<unsigned char>((riff_size >> 8) & 0xFFu)};
    out[6] = std::byte{static_cast<unsigned char>((riff_size >> 16) & 0xFFu)};
    out[7] = std::byte{static_cast<unsigned char>((riff_size >> 24) & 0xFFu)};
}

inline std::vector<std::byte> make_silent_pcm_bytes(std::uint16_t bytes_per_sample, std::uint16_t channels, std::size_t frames)
{
    return std::vector<std::byte>(frames * channels * bytes_per_sample, std::byte{0});
}

inline std::vector<std::byte> make_fmt_payload(std::uint16_t format_tag, std::uint16_t channels, std::uint32_t sample_rate, std::uint16_t bits_per_sample)
{
    const std::uint16_t block_align{static_cast<std::uint16_t>(channels * (bits_per_sample / 8))};
    const std::uint32_t avg_bytes_per_sec{sample_rate * block_align};
    std::vector<std::byte> fmt;
    append_u16_le(fmt, format_tag);
    append_u16_le(fmt, channels);
    append_u32_le(fmt, sample_rate);
    append_u32_le(fmt, avg_bytes_per_sec);
    append_u16_le(fmt, block_align);
    append_u16_le(fmt, bits_per_sample);
    return fmt;
}

inline std::vector<std::byte> make_extensible_fmt_payload(std::uint16_t channels, std::uint32_t sample_rate, std::uint16_t bits_per_sample, std::uint16_t valid_bits, std::uint32_t subformat_tag)
{
    std::vector<std::byte> fmt{make_fmt_payload(0xFFFE, channels, sample_rate, bits_per_sample)};
    append_u16_le(fmt, 22);
    append_u16_le(fmt, valid_bits);
    append_u32_le(fmt, channels == 1 ? 0x4u : 0x3u);
    const std::array<std::uint8_t, 16> guid{
        static_cast<std::uint8_t>(subformat_tag & 0xFFu),
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x10,
        0x00,
        0x80,
        0x00,
        0x00,
        0xAA,
        0x00,
        0x38,
        0x9B,
        0x71
    };
    for (const std::uint8_t value : guid)
    {
        fmt.push_back(std::byte{value});
    }
    return fmt;
}

inline std::vector<std::byte> make_wav(std::span<const std::byte> fmt_payload, std::span<const std::byte> data_payload, bool add_odd_junk = false)
{
    std::vector<std::byte> wav;
    append_tag(wav, "RIFF");
    append_u32_le(wav, 0);
    append_tag(wav, "WAVE");
    if (add_odd_junk)
    {
        const std::array<std::byte, 3> junk{std::byte{'a'}, std::byte{'b'}, std::byte{'c'}};
        append_chunk(wav, "JUNK", junk);
    }
    append_chunk(wav, "fmt ", fmt_payload);
    append_chunk(wav, "data", data_payload);
    patch_riff_size(wav);
    return wav;
}

inline std::uint8_t flac_crc8(std::span<const std::byte> data)
{
    std::uint8_t crc{0};
    for (const std::byte b : data)
    {
        crc ^= static_cast<std::uint8_t>(b);
        for (int i{0}; i < 8; ++i)
        {
            crc = (crc & 0x80u) != 0 ? static_cast<std::uint8_t>((crc << 1) ^ 0x07u) : static_cast<std::uint8_t>(crc << 1);
        }
    }
    return crc;
}

inline std::uint16_t flac_crc16(std::span<const std::byte> data)
{
    std::uint16_t crc{0};
    for (const std::byte b : data)
    {
        crc ^= static_cast<std::uint16_t>(static_cast<std::uint16_t>(static_cast<std::uint8_t>(b)) << 8);
        for (int i{0}; i < 8; ++i)
        {
            crc = (crc & 0x8000u) != 0 ? static_cast<std::uint16_t>((crc << 1) ^ 0x8005u) : static_cast<std::uint16_t>(crc << 1);
        }
    }
    return crc;
}

inline std::vector<std::byte> make_silent_mp3(std::size_t frame_count_chunks = 4)
{
    constexpr std::size_t frame_bytes{384};
    std::vector<std::byte> mp3(frame_count_chunks * frame_bytes, std::byte{0});
    for (std::size_t i{0}; i < frame_count_chunks; ++i)
    {
        const std::size_t offset{i * frame_bytes};
        mp3[offset + 0] = std::byte{0xFF};
        mp3[offset + 1] = std::byte{0xFB};
        mp3[offset + 2] = std::byte{0x94};
        mp3[offset + 3] = std::byte{0xC4};
    }
    return mp3;
}

inline std::vector<std::byte> make_silent_flac(std::uint16_t channels, std::uint32_t sample_rate, std::uint16_t block_size)
{
    const std::uint8_t sr_code{sample_rate == 44100u ? std::uint8_t{0x9} : std::uint8_t{0xA}};
    const std::uint8_t ch_assign{channels == 1 ? std::uint8_t{0x0} : std::uint8_t{0x1}};

    std::vector<std::byte> flac;
    append_tag(flac, "fLaC");

    // STREAMINFO metadata block (last block flag + type 0 + length 34)
    flac.push_back(std::byte{0x80});
    flac.push_back(std::byte{0x00});
    flac.push_back(std::byte{0x00});
    flac.push_back(std::byte{0x22});

    const auto append_u16_be = [&](std::uint16_t value)
    {
        flac.push_back(std::byte{static_cast<unsigned char>((value >> 8) & 0xFFu)});
        flac.push_back(std::byte{static_cast<unsigned char>(value & 0xFFu)});
    };
    const auto append_u24_be = [&](std::uint32_t value)
    {
        flac.push_back(std::byte{static_cast<unsigned char>((value >> 16) & 0xFFu)});
        flac.push_back(std::byte{static_cast<unsigned char>((value >> 8) & 0xFFu)});
        flac.push_back(std::byte{static_cast<unsigned char>(value & 0xFFu)});
    };

    append_u16_be(block_size);
    append_u16_be(block_size);
    append_u24_be(0);
    append_u24_be(0);

    const std::uint64_t packed{
        (static_cast<std::uint64_t>(sample_rate) << 44) |
        (static_cast<std::uint64_t>(channels - 1) << 41) |
        (static_cast<std::uint64_t>(15) << 36) |
        static_cast<std::uint64_t>(block_size)
    };
    for (int shift{56}; shift >= 0; shift -= 8)
    {
        flac.push_back(std::byte{static_cast<unsigned char>((packed >> shift) & 0xFFu)});
    }
    flac.insert(flac.end(), 16, std::byte{0});

    // Single audio frame using CONSTANT zero subframes
    const std::size_t frame_start{flac.size()};
    flac.push_back(std::byte{0xFF});
    flac.push_back(std::byte{0xF8});
    flac.push_back(std::byte{static_cast<unsigned char>((0x7u << 4) | sr_code)});
    flac.push_back(std::byte{static_cast<unsigned char>((ch_assign << 4) | (0x4u << 1))});
    flac.push_back(std::byte{0x00});
    append_u16_be(static_cast<std::uint16_t>(block_size - 1));

    const std::span<const std::byte> header_span{flac.data() + frame_start, flac.size() - frame_start};
    flac.push_back(std::byte{flac_crc8(header_span)});

    for (std::uint16_t ch{0}; ch < channels; ++ch)
    {
        flac.push_back(std::byte{0x00});
        flac.push_back(std::byte{0x00});
        flac.push_back(std::byte{0x00});
    }

    const std::span<const std::byte> frame_span{flac.data() + frame_start, flac.size() - frame_start};
    append_u16_be(flac_crc16(frame_span));
    return flac;
}
} // namespace nori_test
