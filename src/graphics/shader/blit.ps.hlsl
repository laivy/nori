#include "blit.hlsli"

float4 main(pixel_input input) :
    SV_Target
{
    return source_texture.Sample(source_sampler, source_offset + input.uv * source_scale);
}
