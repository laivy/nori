#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "path_geometry.hpp"

namespace
{
bool has_interior(std::span<const nori::graphics::path_edge> edges, nori::math::vec2 center, float inset)
{
    const double width{std::nextafter(inset, std::numeric_limits<float>::infinity())};
    double x{center.x};
    double y{center.y};
    for (std::size_t i{0}; i < edges.size(); ++i)
    {
        const nori::graphics::path_edge& edge{edges[i]};
        const double tx{edge.tangent.x};
        const double ty{edge.tangent.y};
        if (tx * (y - edge.start.y) - ty * (x - edge.start.x) >= width)
        {
            continue;
        }

        const double offset{width / (tx * tx + ty * ty)};
        x = edge.start.x - ty * offset;
        y = edge.start.y + tx * offset;
        double lower{-std::numeric_limits<double>::infinity()};
        double upper{std::numeric_limits<double>::infinity()};
        for (const nori::graphics::path_edge& other : edges.first(i))
        {
            const double slope{other.tangent.x * ty - other.tangent.y * tx};
            const double distance{other.tangent.x * (y - other.start.y) - other.tangent.y * (x - other.start.x)};
            if (slope > 0.0)
            {
                lower = std::max(lower, (width - distance) / slope);
            }
            else if (slope < 0.0)
            {
                upper = std::min(upper, (width - distance) / slope);
            }
            else if (distance < width && nori::math::dot(edge.tangent, other.tangent) < 0.0f)
            {
                return false;
            }
        }
        if (lower > upper)
        {
            return false;
        }
        const double t{std::clamp(0.0, lower, upper)};
        x += tx * t;
        y += ty * t;
    }
    return true;
}
} // namespace

namespace nori::graphics
{
std::optional<draw_operation> build_path_draw(std::span<const math::vec2> points, path_draw_command command, std::vector<path_edge>& edges)
{
    if (points.size() < (command.closed ? 3u : 2u))
    {
        return std::nullopt;
    }

    const std::size_t first{edges.size()};
    command.lower = points.front();
    command.upper = points.front();
    math::vec2 start{command.closed ? points.back() : points.front()};
    double twice_area{};
    for (const math::vec2 end : points)
    {
        if (start == end)
        {
            continue;
        }
        const double dx{static_cast<double>(end.x) - start.x};
        const double dy{static_cast<double>(end.y) - start.y};
        const double length{std::hypot(dx, dy)};
        edges.push_back({start, end, {static_cast<float>(dx / length), static_cast<float>(dy / length)}});
        command.lower = math::min(command.lower, end);
        command.upper = math::max(command.upper, end);
        if (command.closed)
        {
            twice_area += (static_cast<double>(start.x) - points.front().x) * dy - (static_cast<double>(start.y) - points.front().y) * dx;
        }
        start = end;
    }
    if (first == edges.size() || (command.closed && twice_area == 0.0))
    {
        edges.resize(first);
        return std::nullopt;
    }
    if (command.closed)
    {
        if (twice_area < 0.0)
        {
            for (path_edge& edge : std::span{edges}.subspan(first))
            {
                std::swap(edge.start, edge.end);
                edge.tangent = -edge.tangent;
            }
        }
        if (command.outline_width > 0.0f && !has_interior(std::span{edges}.subspan(first), (command.lower + command.upper) * 0.5f, command.outline_width))
        {
            command.outline_width = 0.0f;
        }
    }
    else if (edges.size() == first + 1)
    {
        const line_draw_desc line{edges.back().start, edges.back().end, command.radius * 2, command.color, command.cap};
        edges.pop_back();
        return line;
    }
    else
    {
        constexpr std::uint32_t group_size{16};
        for (std::size_t i{first}; i + group_size <= edges.size(); i += group_size)
        {
            path_edge& head{edges[i]};
            head.group_size = group_size;
            for (const path_edge& edge : std::span{edges}.subspan(i, group_size))
            {
                const math::vec2 offset{edge.end - head.start};
                head.group_radius = std::max({head.group_radius, std::abs(offset.x), std::abs(offset.y)});
            }
        }
    }
    command.first_edge = static_cast<std::uint32_t>(first);
    command.edge_count = static_cast<std::uint32_t>(edges.size() - first);
    return command;
}
} // namespace nori::graphics
