#pragma once
#include <optional>
#include <span>
#include <string_view>

#include <Windows.h>
#include <imm.h>

#include <nori/platform/keyboard.hpp>

namespace nori::platform
{
class text_input
{
public:
    explicit text_input(window_handle window = {});

    void start();
    void stop();
    void set_area(math::ivec2 position, math::uvec2 size, std::int32_t cursor_offset);
    void reset();
    void handle_character(char16_t unit);
    bool handle_ime(UINT message, LPARAM& flags);
    void update_composition(std::wstring_view result_text, std::wstring_view composition, LONG cursor, std::span<const BYTE> attributes);

private:
    enum class mode
    {
        system,
        active,
        stopped
    };

    void position_ime() const;
    void clear_composition();
    void read_composition(LPARAM flags);

    window_handle window_;
    mode mode_;
    char16_t high_surrogate_;
    bool editing_;
    std::optional<CANDIDATEFORM> area_;
};
} // namespace nori::platform
