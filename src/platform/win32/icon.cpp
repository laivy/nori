#include <limits>
#include <vector>

#include "icon.hpp"

namespace nori::platform
{
void icon_deleter::operator()(HICON icon) const
{
    DestroyIcon(icon);
}

result<unique_icon> create_icon(resource::image_view image, std::optional<math::uvec2> hotspot)
{
    const std::size_t count{static_cast<std::size_t>(image.width) * image.height};
    if (image.format != resource::image_format::rgba8_unorm || !count || count > image.data.size() / 4 || count > std::numeric_limits<DWORD>::max() / 4)
    {
        return std::unexpected{error_code::invalid_image};
    }
    if (hotspot && (hotspot->x >= image.width || hotspot->y >= image.height))
    {
        return std::unexpected{error_code::invalid_cursor_hotspot};
    }

    BITMAPINFO bitmap{};
    bitmap.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth = static_cast<LONG>(image.width);
    bitmap.bmiHeader.biHeight = -static_cast<LONG>(image.height);
    bitmap.bmiHeader.biPlanes = 1;
    bitmap.bmiHeader.biBitCount = 32;
    void* pixels{};
    using unique_bitmap = std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(&DeleteObject)>;
    const unique_bitmap color{CreateDIBSection(nullptr, &bitmap, DIB_RGB_COLORS, &pixels, nullptr, 0), &DeleteObject};
    const error_code failure{hotspot ? error_code::cursor_update_failed : error_code::window_update_failed};
    if (!color)
    {
        return std::unexpected{failure};
    }

    const unsigned char* src{reinterpret_cast<const unsigned char*>(image.data.data())};
    unsigned char* dst{static_cast<unsigned char*>(pixels)};
    const std::size_t stride{((image.width + 15) / 16) * 2};
    std::vector<unsigned char> transparency(stride * image.height);
    for (std::size_t i{}; i < count; ++i, src += 4, dst += 4)
    {
        if (src[3] == 0)
        {
            const std::size_t x{i % image.width};
            transparency[i / image.width * stride + x / 8] |= static_cast<unsigned char>(0x80u >> (x % 8));
        }
        dst[0] = static_cast<unsigned char>((src[2] * src[3] + 127) / 255);
        dst[1] = static_cast<unsigned char>((src[1] * src[3] + 127) / 255);
        dst[2] = static_cast<unsigned char>((src[0] * src[3] + 127) / 255);
        dst[3] = src[3];
    }
    const unique_bitmap mask{CreateBitmap(static_cast<int>(image.width), static_cast<int>(image.height), 1, 1, transparency.data()), &DeleteObject};
    if (!mask)
    {
        return std::unexpected{failure};
    }
    ICONINFO info{
        .fIcon = hotspot ? FALSE : TRUE,
        .xHotspot = hotspot ? hotspot->x : 0,
        .yHotspot = hotspot ? hotspot->y : 0,
        .hbmMask = mask.get(),
        .hbmColor = color.get(),
    };
    unique_icon icon{CreateIconIndirect(&info)};
    if (!icon)
    {
        return std::unexpected{failure};
    }
    return icon;
}
} // namespace nori::platform
