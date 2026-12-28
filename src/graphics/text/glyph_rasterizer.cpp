#include <algorithm>
#include <bit>
#include <cstdint>

#include "text/glyph_rasterizer.hpp"

namespace nori::graphics::text
{
result<glyph_masks> glyph_rasterizer::raster_outline(IDWriteFontFace* face, std::uint16_t index, float em_size, bool sideways, float thickness, RECT bounds)
{
    const std::uint32_t width{static_cast<std::uint32_t>(bounds.right - bounds.left)};
    const std::uint32_t height{static_cast<std::uint32_t>(bounds.bottom - bounds.top)};
    if (!prepare(width, height))
    {
        return std::unexpected{error_code::resource_creation_failed};
    }

    const auto make_geometry = [&](const auto& populate) -> Microsoft::WRL::ComPtr<ID2D1PathGeometry>
    {
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geometry;
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(factory_->CreatePathGeometry(&geometry)) ||
            FAILED(geometry->Open(&sink)) ||
            FAILED(populate(sink.Get())) ||
            FAILED(sink->Close()))
        {
            return {};
        }
        return geometry;
    };

    const Microsoft::WRL::ComPtr<ID2D1PathGeometry> contour{make_geometry([&](ID2D1GeometrySink* sink)
    {
        return face->GetGlyphRunOutline(em_size, &index, nullptr, nullptr, 1, sideways, FALSE, sink);
    })};
    if (!contour)
    {
        return std::unexpected{error_code::resource_creation_failed};
    }

    const Microsoft::WRL::ComPtr<ID2D1PathGeometry> widened{make_geometry([&](ID2D1GeometrySink* sink)
    {
        return contour->Widen(thickness * 2.0f, stroke_.Get(), nullptr, 0.1f, sink);
    })};
    if (!widened)
    {
        return std::unexpected{error_code::resource_creation_failed};
    }

    const Microsoft::WRL::ComPtr<ID2D1PathGeometry> outer{make_geometry([&](ID2D1GeometrySink* sink)
    {
        return widened->CombineWithGeometry(contour.Get(), D2D1_COMBINE_MODE_EXCLUDE, nullptr, 0.1f, sink);
    })};
    if (!outer)
    {
        return std::unexpected{error_code::resource_creation_failed};
    }

    glyph_masks coverage{std::vector<std::byte>(static_cast<std::size_t>(width) * height), std::vector<std::byte>(static_cast<std::size_t>(width) * height)};
    if (!draw(outer.Get(), bounds, coverage.outline) || !draw(contour.Get(), bounds, coverage.fill))
    {
        return std::unexpected{error_code::resource_creation_failed};
    }
    for (std::size_t i{}; i < coverage.fill.size(); ++i)
    {
        coverage.outline[i] = std::min(coverage.outline[i], std::byte{static_cast<unsigned char>(255 - std::to_integer<int>(coverage.fill[i]))});
    }
    return coverage;
}

glyph_rasterizer::raster_surface::raster_surface() :
    dc{nullptr},
    bitmap{nullptr},
    previous{nullptr},
    pixels{nullptr},
    width{0},
    height{0}
{
}

glyph_rasterizer::raster_surface::~raster_surface()
{
    if (previous)
    {
        SelectObject(dc, previous);
    }
    if (bitmap)
    {
        DeleteObject(bitmap);
    }
    if (dc)
    {
        DeleteDC(dc);
    }
}

bool glyph_rasterizer::raster_surface::reserve(std::uint32_t target_width, std::uint32_t target_height)
{
    if (target_width <= width && target_height <= height)
    {
        return true;
    }
    if (!dc)
    {
        dc = CreateCompatibleDC(nullptr);
        if (!dc)
        {
            return false;
        }
    }
    const std::uint32_t capacity_width{std::bit_ceil(std::max(target_width, width))};
    const std::uint32_t capacity_height{std::bit_ceil(std::max(target_height, height))};
    BITMAPINFO info{};
    info.bmiHeader = {sizeof(BITMAPINFOHEADER), static_cast<LONG>(capacity_width), -static_cast<LONG>(capacity_height), 1, 32, BI_RGB};
    void* new_pixels{};
    const HBITMAP new_bitmap{CreateDIBSection(dc, &info, DIB_RGB_COLORS, &new_pixels, nullptr, 0)};
    if (!new_bitmap)
    {
        return false;
    }
    const HGDIOBJ old_object{SelectObject(dc, new_bitmap)};
    if (!old_object || old_object == HGDI_ERROR)
    {
        DeleteObject(new_bitmap);
        return false;
    }
    if (bitmap)
    {
        DeleteObject(bitmap);
    }
    else
    {
        previous = old_object;
    }
    bitmap = new_bitmap;
    pixels = new_pixels;
    width = capacity_width;
    height = capacity_height;
    return true;
}

bool glyph_rasterizer::prepare(std::uint32_t width, std::uint32_t height)
{
    if (!factory_ && FAILED(D2D1CreateFactory<ID2D1Factory>(D2D1_FACTORY_TYPE_SINGLE_THREADED, &factory_)))
    {
        return false;
    }
    if (!stroke_)
    {
        D2D1_STROKE_STYLE_PROPERTIES properties{D2D1::StrokeStyleProperties()};
        properties.lineJoin = D2D1_LINE_JOIN_ROUND;
        if (FAILED(factory_->CreateStrokeStyle(properties, nullptr, 0, &stroke_)))
        {
            return false;
        }
    }
    if (!surface_.reserve(width, height))
    {
        return false;
    }
    if (!target_)
    {
        const D2D1_RENDER_TARGET_PROPERTIES properties{D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f)};
        if (FAILED(factory_->CreateDCRenderTarget(&properties, &target_)))
        {
            return false;
        }
    }
    if (!brush_ && FAILED(target_->CreateSolidColorBrush(D2D1::ColorF{D2D1::ColorF::White}, &brush_)))
    {
        return false;
    }
    const RECT capacity{0, 0, static_cast<LONG>(surface_.width), static_cast<LONG>(surface_.height)};
    return SUCCEEDED(target_->BindDC(surface_.dc, &capacity));
}

bool glyph_rasterizer::draw(ID2D1Geometry* geometry, RECT bounds, std::vector<std::byte>& coverage)
{
    target_->BeginDraw();
    target_->Clear(D2D1::ColorF{0.0f, 0.0f, 0.0f, 0.0f});
    target_->SetTransform(D2D1::Matrix3x2F::Translation(-static_cast<float>(bounds.left), -static_cast<float>(bounds.top)));
    target_->FillGeometry(geometry, brush_.Get());
    if (const HRESULT hr{target_->EndDraw()}; FAILED(hr))
    {
        if (hr == D2DERR_RECREATE_TARGET)
        {
            brush_.Reset();
            target_.Reset();
        }
        return false;
    }
    const std::size_t width{static_cast<std::size_t>(bounds.right - bounds.left)};
    const std::size_t height{static_cast<std::size_t>(bounds.bottom - bounds.top)};
    const std::byte* const pixels{static_cast<const std::byte*>(surface_.pixels)};
    for (std::size_t y{}; y < height; ++y)
    {
        for (std::size_t x{}; x < width; ++x)
        {
            coverage[y * width + x] = pixels[(y * surface_.width + x) * 4 + 3];
        }
    }
    return true;
}
} // namespace nori::graphics::text
