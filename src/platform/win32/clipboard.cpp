#include <cstring>
#include <memory>
#include <type_traits>

#include <Windows.h>

#include <nori/core/win32.hpp>
#include <nori/platform/clipboard.hpp>

namespace
{
namespace platform = nori::platform;

platform::result<std::string> read_text()
{
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT))
    {
        return {};
    }
    const HANDLE data{GetClipboardData(CF_UNICODETEXT)};
    if (!data)
    {
        return std::unexpected{platform::error_code::clipboard_read_failed};
    }
    const wchar_t* const buffer{static_cast<const wchar_t*>(GlobalLock(data))};
    if (!buffer)
    {
        return std::unexpected{platform::error_code::clipboard_read_failed};
    }
    const std::wstring_view contents{buffer, GlobalSize(data) / sizeof(wchar_t)};
    const std::size_t length{contents.find(L'\0')};
    std::string text;
    if (length != std::wstring_view::npos)
    {
        text = nori::core::utf16_to_utf8(contents.substr(0, length));
    }
    GlobalUnlock(data);
    if (length != 0 && text.empty())
    {
        return std::unexpected{platform::error_code::invalid_clipboard_text};
    }
    return text;
}
} // namespace

namespace nori::platform
{
result<std::string> clipboard_text()
{
    if (!OpenClipboard(nullptr))
    {
        return std::unexpected{error_code::clipboard_unavailable};
    }
    auto text{read_text()};
    CloseClipboard();
    return text;
}

result<void> set_clipboard_text(std::string_view text)
{
    const std::wstring wide{core::utf8_to_utf16(text)};
    if ((!text.empty() && wide.empty()) || wide.contains(L'\0'))
    {
        return std::unexpected{error_code::invalid_clipboard_text};
    }

    const std::size_t bytes{(wide.size() + 1) * sizeof(wchar_t)};
    std::unique_ptr<std::remove_pointer_t<HGLOBAL>, decltype(&GlobalFree)> data{GlobalAlloc(GMEM_MOVEABLE, bytes), &GlobalFree};
    if (!data)
    {
        return std::unexpected{error_code::clipboard_write_failed};
    }
    void* const buffer{GlobalLock(data.get())};
    if (!buffer)
    {
        return std::unexpected{error_code::clipboard_write_failed};
    }
    std::memcpy(buffer, wide.c_str(), bytes);
    GlobalUnlock(data.get());

    const std::unique_ptr<std::remove_pointer_t<HWND>, decltype(&DestroyWindow)> owner{
        CreateWindowExW(0, L"STATIC", nullptr, 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, nullptr, nullptr), &DestroyWindow
    };
    if (!owner || !OpenClipboard(owner.get()))
    {
        return std::unexpected{error_code::clipboard_unavailable};
    }
    if (!EmptyClipboard() || !SetClipboardData(CF_UNICODETEXT, data.get()))
    {
        CloseClipboard();
        return std::unexpected{error_code::clipboard_write_failed};
    }
    data.release();
    CloseClipboard();
    return {};
}
} // namespace nori::platform
