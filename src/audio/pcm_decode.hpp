#pragma once
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <vector>

#include <miniaudio.h>

namespace nori::audio
{
inline constexpr std::size_t pcm_chunk_frames{4096};

enum class pcm_decode_error
{
    read_failed,
    empty,
    size_limit
};

struct decoded_pcm
{
    std::vector<std::byte> data;
    std::uint64_t frame_count;
};

std::expected<decoded_pcm, pcm_decode_error> decode_pcm(ma_decoder& decoder, std::span<std::byte> scratch, std::optional<std::size_t> byte_limit);
} // namespace nori::audio
