Texture2D<float> depth_map : register(t0);
SamplerComparisonState comparison_sampler : register(s0);
SamplerState point_sampler : register(s1);

float4 main(float4 position : SV_Position) : SV_Target
{
    const float2 uv = float2(0.25 + position.x * 0.25, 0.5);
    return float4(
        depth_map.SampleCmpLevelZero(comparison_sampler, uv, 0.75),
        depth_map.SampleCmpLevelZero(comparison_sampler, uv, 0.5),
        depth_map.SampleCmpLevelZero(comparison_sampler, uv, 1.0),
        depth_map.SampleLevel(point_sampler, uv, 0));
}
