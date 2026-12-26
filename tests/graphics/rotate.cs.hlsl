StructuredBuffer<float4> source : register(t0);
RWStructuredBuffer<float4> destination : register(u0);
RWTexture2D<float4> output_image : register(u1);

[numthreads(1, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    const float4 color = source[id.x].yzxw;
    destination[id.x] = color;
    output_image[id.xy] = color;
}
