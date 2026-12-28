#include <cassert>

#include "pcm_decode.hpp"

namespace nori::audio
{
std::expected<decoded_pcm, pcm_decode_error> decode_pcm(ma_decoder& decoder, std::span<std::byte> scratch, std::optional<std::size_t> byte_limit)
{
    const std::size_t frame_bytes{ma_get_bytes_per_frame(decoder.outputFormat, decoder.outputChannels)};
    assert(frame_bytes > 0 && scratch.size() >= pcm_chunk_frames * frame_bytes);
    decoded_pcm pcm{};
    while (true)
    {
        ma_uint64 frames_read{0};
        const ma_result res{ma_decoder_read_pcm_frames(&decoder, scratch.data(), pcm_chunk_frames, &frames_read)};
        if (frames_read > 0)
        {
            if (byte_limit)
            {
                const std::size_t chunk_bytes{static_cast<std::size_t>(frames_read) * frame_bytes};
                if (chunk_bytes > *byte_limit - pcm.data.size())
                {
                    return std::unexpected{pcm_decode_error::size_limit};
                }
                pcm.data.append_range(scratch.first(chunk_bytes));
            }
            pcm.frame_count += frames_read;
        }
        if (res == MA_AT_END || frames_read == 0)
        {
            break;
        }
        if (res != MA_SUCCESS)
        {
            return std::unexpected{pcm_decode_error::read_failed};
        }
    }

    if (pcm.frame_count == 0)
    {
        return std::unexpected{pcm_decode_error::empty};
    }
    return pcm;
}
} // namespace nori::audio
