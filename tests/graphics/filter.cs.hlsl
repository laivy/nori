Texture2D<float4> source : register(t0);
SamplerState source_sampler : register(s0);
RWTexture2D<unorm float4> destination : register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    uint width;
    uint height;
    destination.GetDimensions(width, height);
    if (id.x >= width || id.y >= height)
    {
        return;
    }

    float2 uv = (float2(id.xy) + 0.5) / float2(width, height);
    destination[id.xy] = source.SampleLevel(source_sampler, uv, 0).gbra;
}
