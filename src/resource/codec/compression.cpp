#include <utility>

#include <zstd.h>

#include "compression.hpp"
#include "format.hpp"

namespace nori::resource::codec
{
compressor::compressor() :
    context_{ZSTD_createCCtx()}
{
}

std::span<const std::byte> compressor::compress(std::span<const std::byte> input)
{
    const std::size_t raw_size{input.size()};
    if (!context_ || raw_size < compression_threshold)
    {
        return {};
    }

    const std::size_t bound{ZSTD_compressBound(raw_size)};
    if (ZSTD_isError(bound))
    {
        return {};
    }

    if (buffer_.size() < bound)
    {
        buffer_.resize(bound);
    }

    const std::size_t written{ZSTD_compressCCtx(context_.get(), buffer_.data(), bound, input.data(), input.size(), zstd_compression_level)};
    if (ZSTD_isError(written) || written >= raw_size)
    {
        return {};
    }

    return std::span<const std::byte>{buffer_}.first(written);
}

void compressor::context_deleter::operator()(ZSTD_CCtx_s* context) const
{
    ZSTD_freeCCtx(context);
}

decompressor::decompressor() :
    context_{nullptr}
{
}

result<std::vector<std::byte>> decompressor::decompress(std::span<const std::byte> compressed, std::optional<std::size_t> expected_size)
{
    if (compressed.empty())
    {
        return std::unexpected{error_code::invalid_format};
    }

    const std::size_t frame_size{ZSTD_findFrameCompressedSize(compressed.data(), compressed.size())};
    if (ZSTD_isError(frame_size) || frame_size != compressed.size())
    {
        return std::unexpected{error_code::invalid_format};
    }

    const unsigned long long content_size{ZSTD_getFrameContentSize(compressed.data(), compressed.size())};
    if (content_size == ZSTD_CONTENTSIZE_ERROR || content_size == ZSTD_CONTENTSIZE_UNKNOWN || !std::in_range<std::size_t>(content_size) || (expected_size && content_size != *expected_size))
    {
        return std::unexpected{error_code::invalid_format};
    }

    if (!context_)
    {
        context_.reset(ZSTD_createDCtx());
        if (!context_)
        {
            return std::unexpected{error_code::io_failure};
        }
    }

    std::vector<std::byte> output{static_cast<std::size_t>(content_size)};
    const std::size_t written{ZSTD_decompressDCtx(context_.get(), output.data(), output.size(), compressed.data(), compressed.size())};
    if (ZSTD_isError(written) || written != output.size())
    {
        return std::unexpected{error_code::invalid_format};
    }

    return output;
}

void decompressor::context_deleter::operator()(ZSTD_DCtx_s* context) const
{
    ZSTD_freeDCtx(context);
}
} // namespace nori::resource::codec
