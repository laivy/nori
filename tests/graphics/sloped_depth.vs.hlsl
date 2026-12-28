float4 main(uint vertex_id : SV_VertexID) : SV_Position
{
    const float2 corner = float2((vertex_id << 1) & 2, vertex_id & 2);
    const float depth = 0.25 + 0.25 * corner.x;
    return float4(corner * float2(2.0, -2.0) + float2(-1.0, 1.0), depth, 1.0);
}
