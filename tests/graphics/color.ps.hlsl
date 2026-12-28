StructuredBuffer<float4> colors : register(t0);

float4 main() : SV_Target
{
    return colors[0];
}
