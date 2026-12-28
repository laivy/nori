#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <nori/graphics/error_code.hpp>

namespace nori::graphics::text
{
struct glyph_masks
{
    std::vector<std::byte> fill;
    std::vector<std::byte> outline;
};

class glyph_rasterizer
{
public:
    result<glyph_masks> raster_outline(IDWriteFontFace* face, std::uint16_t index, float em_size, bool sideways, float thickness, RECT bounds);

private:
    struct raster_surface
    {
        raster_surface();
        ~raster_surface();

        raster_surface(const raster_surface&) = delete;
        raster_surface(raster_surface&&) = delete;
        raster_surface& operator=(const raster_surface&) = delete;
        raster_surface& operator=(raster_surface&&) = delete;

        bool reserve(std::uint32_t target_width, std::uint32_t target_height);

        HDC dc;
        HBITMAP bitmap;
        HGDIOBJ previous;
        void* pixels;
        std::uint32_t width;
        std::uint32_t height;
    };

    bool prepare(std::uint32_t width, std::uint32_t height);
    bool draw(ID2D1Geometry* geometry, RECT bounds, std::vector<std::byte>& coverage);

    Microsoft::WRL::ComPtr<ID2D1Factory> factory_;
    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> stroke_;
    raster_surface surface_;
    Microsoft::WRL::ComPtr<ID2D1DCRenderTarget> target_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> brush_;
};
} // namespace nori::graphics::text
