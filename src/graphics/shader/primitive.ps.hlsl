#include "primitive.hlsli"

Texture2D source_texture : register(t0);
SamplerState source_sampler : register(s0);

struct path_edge
{
    float2 start;
    float2 end;
    float2 tangent;
    float group_radius;
    uint group_size;
};

StructuredBuffer<path_edge> edges : register(t1);

static const uint cap_square = 1;
static const uint cap_round = 2;
static const uint join_miter = 0;
static const uint join_round = 2;

struct pixel_footprint
{
    float2 dx;
    float2 dy;
    float2 size;
};

float projected_width(pixel_footprint pixel, float2 direction)
{
    return abs(dot(pixel.dx, direction)) + abs(dot(pixel.dy, direction));
}

float2 normal(float2 tangent)
{
    return float2(-tangent.y, tangent.x);
}

float polygon_coverage(pixel_input input, pixel_footprint pixel)
{
    float outer = 1;
    float inner = input.outline_width > 0 ? 1 : 0;
    for (uint i = 0; i < input.edges.y; ++i)
    {
        const path_edge edge = edges[input.edges.x + i];
        const float2 n = normal(edge.tangent);
        const float distance = dot(input.uv - edge.start, n);
        const float width = projected_width(pixel, n);
        outer = min(outer, saturate(distance / width + 0.5f));
        inner = min(inner, saturate((distance - input.outline_width) / width + 0.5f));
        if (outer == 0)
        {
            break;
        }
    }
    return outer - inner;
}

float round_coverage(float2 offset, float radius, pixel_footprint pixel)
{
    const float d = length(offset);
    const float width = d > 0 ? projected_width(pixel, offset / d) : max(pixel.size.x, pixel.size.y);
    return saturate((radius - d) / width + 0.5f);
}

float join_coverage(float2 offset, float2 incoming, float2 outgoing, pixel_input input, pixel_footprint pixel)
{
    if (input.join == join_round)
    {
        return round_coverage(offset, input.radius, pixel);
    }
    if (all(incoming == outgoing) || dot(offset, incoming) < 0 || dot(offset, outgoing) > 0)
    {
        return 0;
    }

    const float2 a = normal(incoming);
    const float2 b = normal(outgoing);
    const float side_a = (input.radius - abs(dot(offset, a))) / projected_width(pixel, a);
    const float side_b = (input.radius - abs(dot(offset, b))) / projected_width(pixel, b);
    float distance = min(side_a, side_b);
    const float cosine = sqrt(saturate(0.5f * (1 + dot(incoming, outgoing))));
    if (input.join != join_miter || cosine < 0.25f)
    {
        const float2 bisector = normalize(incoming - outgoing);
        distance = min(distance, (input.radius * cosine - dot(offset, bisector)) / projected_width(pixel, bisector));
    }
    return saturate(distance + 0.5f);
}

float polyline_coverage(pixel_input input, pixel_footprint pixel)
{
    float coverage = 0;
    float2 previous = 0;
    const float margin = 4 * (input.radius + max(pixel.size.x, pixel.size.y));
    for (uint i = 0; i < input.edges.y; ++i)
    {
        const path_edge edge = edges[input.edges.x + i];
        const float2 start = input.uv - edge.start;
        if (edge.group_size > 0 && any(abs(start) > edge.group_radius + margin))
        {
            i += edge.group_size - 1;
            previous = edges[input.edges.x + i].tangent;
            continue;
        }
        const float2 end = input.uv - edge.end;
        const float2 tangent = edge.tangent;
        const float2 n = normal(tangent);
        const float across = dot(start, n);
        const float width = projected_width(pixel, n);
        const float side = saturate((across + input.radius) / width + 0.5f) - saturate((across - input.radius) / width + 0.5f);
        const float from_start = dot(start, tangent);
        const float to_end = -dot(end, tangent);
        const float along = projected_width(pixel, tangent);
        const float extension = input.cap == cap_square ? input.radius : 0;
        float first = step(0, from_start);
        float last = step(0, to_end);
        if (i == 0)
        {
            first = saturate((from_start + extension) / along + 0.5f);
            if (input.cap == cap_round)
            {
                coverage = max(coverage, round_coverage(start, input.radius, pixel));
            }
        }
        else
        {
            coverage = max(coverage, join_coverage(start, previous, tangent, input, pixel));
        }
        if (i + 1 == input.edges.y)
        {
            last = saturate((to_end + extension) / along + 0.5f);
            if (input.cap == cap_round)
            {
                coverage = max(coverage, round_coverage(end, input.radius, pixel));
            }
        }
        coverage = max(coverage, side * first * last);
        if (coverage == 1)
        {
            break;
        }
        previous = tangent;
    }
    return coverage;
}

float shape_coverage(pixel_input input, pixel_footprint pixel, float inset)
{
    const float2 half_size = input.half_size - inset;
    const float2 p = abs(input.uv);
    const float2 coverage = saturate((p + half_size) / pixel.size + 0.5f) - saturate((p - half_size) / pixel.size + 0.5f);
    const float box = coverage.x * coverage.y;
    if (input.type == primitive_ellipse)
    {
        const float2 q = input.uv / half_size;
        const float d = length(q);
        if (d == 0)
        {
            return box;
        }
        const float width = projected_width(pixel, q / d / half_size);
        return min(box, saturate((1 - d) / width + 0.5f));
    }

    const float radius = max(input.radius - inset, 0);
    const float2 corner = p - half_size + radius;
    if (radius == 0 || any(corner <= 0))
    {
        return box;
    }
    const float distance_to_center = length(corner);
    const float width = projected_width(pixel, sign(input.uv) * corner / distance_to_center);
    return min(box, saturate((radius - distance_to_center) / width + 0.5f));
}

float4 main(pixel_input input) :
    SV_Target
{
    float4 color = input.color;
    if (input.type == primitive_texture)
    {
        color *= source_texture.Sample(source_sampler, clamp(input.uv, input.lower, input.upper));
    }
    else
    {
        pixel_footprint pixel;
        pixel.dx = ddx(input.uv);
        pixel.dy = ddy(input.uv);
        pixel.size = abs(pixel.dx) + abs(pixel.dy);
        if (input.type == primitive_polygon)
        {
            color.a *= polygon_coverage(input, pixel);
        }
        else if (input.type == primitive_polyline)
        {
            color.a *= polyline_coverage(input, pixel);
        }
        else
        {
            float coverage = shape_coverage(input, pixel, 0);
            if (input.outline_width > 0 && all(input.outline_width < input.half_size))
            {
                coverage -= shape_coverage(input, pixel, input.outline_width);
            }
            color.a *= saturate(coverage);
        }
    }
    return float4(color.rgb * color.a, color.a);
}
