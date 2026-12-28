#include <algorithm>
#include <string>
#include <vector>

#include <nori/core/win32.hpp>
#include <nori/platform/win32.hpp>

#include "event_queue.hpp"
#include "text_input.hpp"
#include "window_state.hpp"

namespace
{
template <typename Buffer>
Buffer read_buffer(HIMC context, DWORD index)
{
    const LONG bytes{ImmGetCompositionStringW(context, index, nullptr, 0)};
    constexpr LONG unit_size{sizeof(typename Buffer::value_type)};
    if (bytes <= 0 || bytes % unit_size)
    {
        return {};
    }
    Buffer buffer;
    buffer.resize(static_cast<std::size_t>(bytes / unit_size));
    if (ImmGetCompositionStringW(context, index, buffer.data(), static_cast<DWORD>(bytes)) != bytes)
    {
        return {};
    }
    return buffer;
}

std::uint32_t codepoint_offset(std::wstring_view text, std::size_t offset)
{
    const std::wstring_view prefix{text.substr(0, offset)};
    return static_cast<std::uint32_t>(std::ranges::count_if(prefix, [](wchar_t unit)
    {
        return !IS_LOW_SURROGATE(unit);
    }));
}

bool is_target(BYTE attribute)
{
    return attribute == ATTR_TARGET_CONVERTED || attribute == ATTR_TARGET_NOTCONVERTED;
}
} // namespace

namespace nori::platform
{
text_input::text_input(window_handle window) :
    window_{window},
    mode_{mode::system},
    high_surrogate_{},
    editing_{false},
    area_{}
{
}

void text_input::start()
{
    if (mode_ == mode::active)
    {
        return;
    }
    const HWND hwnd{native_window_handle(window_)};
    const bool restore{mode_ == mode::stopped};
    mode_ = mode::active;
    high_surrogate_ = 0;
    if (restore)
    {
        ImmAssociateContextEx(hwnd, nullptr, IACE_DEFAULT);
    }
    if (GetFocus() == hwnd)
    {
        position_ime();
    }
}

void text_input::stop()
{
    if (mode_ == mode::stopped)
    {
        return;
    }
    mode_ = mode::stopped;
    reset();
    ImmAssociateContext(native_window_handle(window_), nullptr);
}

void text_input::set_area(math::ivec2 position, math::uvec2 size, std::int32_t cursor_offset)
{
    area_ = CANDIDATEFORM{
        .dwStyle = CFS_EXCLUDE,
        .ptCurrentPos = {position.x + cursor_offset, position.y},
        .rcArea = {position.x, position.y, position.x + static_cast<LONG>(size.x), position.y + static_cast<LONG>(size.y)},
    };
    if (mode_ == mode::active && GetFocus() == native_window_handle(window_))
    {
        position_ime();
    }
}

void text_input::reset()
{
    high_surrogate_ = 0;
    if (editing_)
    {
        clear_composition();
        const HWND hwnd{native_window_handle(window_)};
        if (const HIMC context{ImmGetContext(hwnd)})
        {
            ImmNotifyIME(context, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
            ImmReleaseContext(hwnd, context);
        }
    }
}

void text_input::handle_character(char16_t unit)
{
    if (mode_ == mode::stopped)
    {
        return;
    }
    if (IS_HIGH_SURROGATE(unit))
    {
        high_surrogate_ = unit;
        return;
    }
    char32_t codepoint{unit};
    if (IS_LOW_SURROGATE(unit))
    {
        if (!high_surrogate_)
        {
            return;
        }
        codepoint = 0x10000u + ((high_surrogate_ - 0xD800u) << 10) + (unit - 0xDC00u);
    }
    high_surrogate_ = 0;
    if (codepoint >= 0x20 && codepoint != 0x7F)
    {
        enqueue_event(text_input_event{window_, codepoint});
    }
}

bool text_input::handle_ime(UINT message, LPARAM& flags)
{
    if (mode_ == mode::system)
    {
        return false;
    }
    switch (message)
    {
    case WM_IME_SETCONTEXT:
    {
        flags &= ~static_cast<LPARAM>(ISC_SHOWUICOMPOSITIONWINDOW);
        return false;
    }
    case WM_IME_STARTCOMPOSITION:
    {
        if (mode_ == mode::active)
        {
            position_ime();
        }
        return true;
    }
    case WM_IME_COMPOSITION:
    {
        if (mode_ == mode::active)
        {
            read_composition(flags);
        }
        return true;
    }
    case WM_IME_ENDCOMPOSITION:
    {
        clear_composition();
        return true;
    }
    case WM_IME_CHAR:
    {
        return true;
    }
    default:
        return false;
    }
}

void text_input::update_composition(std::wstring_view result_text, std::wstring_view composition, LONG cursor, std::span<const BYTE> attributes)
{
    if (!result_text.empty())
    {
        clear_composition();
        high_surrogate_ = 0;
        for (const auto unit : result_text)
        {
            handle_character(unit);
        }
        high_surrogate_ = 0;
    }

    text_editing_event editing_event{.window = window_, .text = core::utf16_to_utf8(composition)};
    if (editing_event.text.empty())
    {
        clear_composition();
        return;
    }
    editing_event.cursor = codepoint_offset(composition, cursor < 0 ? composition.size() : static_cast<std::size_t>(cursor));
    editing_event.selection_start = editing_event.cursor;
    if (attributes.size() == composition.size())
    {
        const auto start{std::ranges::find_if(attributes, is_target)};
        if (start != attributes.end())
        {
            const auto end{std::find_if_not(start, attributes.end(), is_target)};
            editing_event.selection_start = codepoint_offset(composition, static_cast<std::size_t>(start - attributes.begin()));
            editing_event.selection_length = codepoint_offset(composition, static_cast<std::size_t>(end - attributes.begin())) - editing_event.selection_start;
        }
    }
    editing_ = true;
    enqueue_event(std::move(editing_event));
}

void text_input::position_ime() const
{
    if (!area_)
    {
        return;
    }
    const HWND hwnd{native_window_handle(window_)};
    if (const HIMC context{ImmGetContext(hwnd)})
    {
        CANDIDATEFORM candidate{*area_};
        COMPOSITIONFORM composition{.dwStyle = CFS_POINT, .ptCurrentPos = candidate.ptCurrentPos};
        ImmSetCompositionWindow(context, &composition);
        ImmSetCandidateWindow(context, &candidate);
        ImmReleaseContext(hwnd, context);
    }
}

void text_input::clear_composition()
{
    if (editing_)
    {
        editing_ = false;
        enqueue_event(text_editing_event{.window = window_});
    }
}

void text_input::read_composition(LPARAM flags)
{
    const HWND hwnd{native_window_handle(window_)};
    const HIMC context{ImmGetContext(hwnd)};
    if (!context)
    {
        clear_composition();
        return;
    }
    std::wstring result_text;
    if (flags & GCS_RESULTSTR)
    {
        result_text = read_buffer<std::wstring>(context, GCS_RESULTSTR);
    }
    std::wstring composition;
    std::vector<BYTE> attributes;
    LONG cursor{-1};
    if (flags & (GCS_COMPSTR | GCS_COMPATTR | GCS_CURSORPOS | GCS_COMPCLAUSE))
    {
        composition = read_buffer<std::wstring>(context, GCS_COMPSTR);
        attributes = read_buffer<std::vector<BYTE>>(context, GCS_COMPATTR);
        cursor = ImmGetCompositionStringW(context, GCS_CURSORPOS, nullptr, 0);
    }
    ImmReleaseContext(hwnd, context);
    update_composition(result_text, composition, cursor, attributes);
}

void start_text_input(window_handle window)
{
    lookup_window(window).text.start();
}

void stop_text_input(window_handle window)
{
    lookup_window(window).text.stop();
}

void set_text_input_area(window_handle window, math::ivec2 position, math::uvec2 size, std::int32_t cursor_offset)
{
    lookup_window(window).text.set_area(position, size, cursor_offset);
}
} // namespace nori::platform
