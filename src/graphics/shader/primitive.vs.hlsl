#include "primitive.hlsli"

struct primitive_instance
{
    uint type;
    float _; // 패딩

    float2 axis_x;
    float2 axis_y;
    float2 translation;
    float2 size;

    float2 half_size;
    float radius;
    float outline_width;

    float2 uv_start;
    float2 uv_end;
    float2 half_texel;

    uint first_edge;
    uint edge_count;
    uint cap;
    uint join;

    float4 color;
};

cbuffer primitive_constants : register(b0)
{
    float2 target_size;
    float2 padding;
    primitive_instance instances[256];
}

pixel_input main(uint vertex_id : SV_VertexID, uint instance_id : SV_InstanceID)
{
    static const float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(0, 1),
        float2(0, 1), float2(1, 0), float2(1, 1)
    };
    const primitive_instance item = instances[instance_id];
    const float2 corner = corners[vertex_id];
    const bool is_shape = item.type != primitive_texture;
    const float2 local = is_shape ? (corner * 2 - 1) * item.size : corner * item.size;
    const float2 pixel = item.translation + local.x * item.axis_x + local.y * item.axis_y;
    pixel_input output;
    output.position = float4(pixel / target_size * float2(2, -2) + float2(-1, 1), 0, 1);
    const bool use_local = item.type == primitive_rectangle || item.type == primitive_ellipse;
    output.uv = use_local ? local : lerp(item.uv_start, item.uv_end, corner);
    output.lower = min(item.uv_start, item.uv_end) + item.half_texel;
    output.upper = max(item.uv_start, item.uv_end) - item.half_texel;
    output.half_size = item.half_size;
    output.type = item.type;
    output.radius = item.radius;
    output.outline_width = item.outline_width;
    output.edges = uint2(item.first_edge, item.edge_count);
    output.cap = item.cap;
    output.join = item.join;
    output.color = item.color;
    return output;
}
