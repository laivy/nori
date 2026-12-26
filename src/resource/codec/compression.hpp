#pragma once
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include <nori/resource/error_code.hpp>

struct ZSTD_CCtx_s;
struct ZSTD_DCtx_s;

namespace nori::resource::codec
{
class compressor
{
public:
    compressor();
    ~compressor() = default;

    compressor(const compressor&) = delete;
    compressor(compressor&& other) noexcept = default;
    compressor& operator=(const compressor&) = delete;
    compressor& operator=(compressor&& other) noexcept = default;

    std::span<const std::byte> compress(std::span<const std::byte> input);

private:
    struct context_deleter
    {
        void operator()(ZSTD_CCtx_s* context) const;
    };

    std::unique_ptr<ZSTD_CCtx_s, context_deleter> context_;
    std::vector<std::byte> buffer_;
};

class decompressor
{
public:
    decompressor();
    ~decompressor() = default;

    decompressor(const decompressor&) = delete;
    decompressor(decompressor&& other) noexcept = default;
    decompressor& operator=(const decompressor&) = delete;
    decompressor& operator=(decompressor&& other) noexcept = default;

    result<std::vector<std::byte>> decompress(std::span<const std::byte> compressed, std::optional<std::size_t> expected_size);

private:
    struct context_deleter
    {
        void operator()(ZSTD_DCtx_s* context) const;
    };

    std::unique_ptr<ZSTD_DCtx_s, context_deleter> context_;
};
} // namespace nori::resource::codec
