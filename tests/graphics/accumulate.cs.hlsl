cbuffer parameters : register(b0)
{
    float increment;
};

RWTexture2D<float> destination : register(u0);

[numthreads(1, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    destination[id.xy] = destination[id.xy] * 2.0 + increment;
}
