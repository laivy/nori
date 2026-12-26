#pragma once
#include <string>
#include <string_view>

namespace nori::platform
{
template <typename Char, typename Callback>
bool consume_console_lines(std::basic_string<Char>& line, std::basic_string_view<Char> chunk, Callback&& on_line)
{
    for (const Char ch : chunk)
    {
        if (ch == static_cast<Char>('\n'))
        {
            const bool keep_going{on_line(line)};
            line.clear();
            if (!keep_going)
            {
                return false;
            }
        }
        else if (ch != static_cast<Char>('\r'))
        {
            line.push_back(ch);
        }
    }
    return true;
}
} // namespace nori::platform
