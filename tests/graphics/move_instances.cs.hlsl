struct instance
{
    float2 position;
    float2 delta;
};

RWStructuredBuffer<instance> instances : register(u0);

[numthreads(64, 1, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
    uint count, stride;
    instances.GetDimensions(count, stride);
    if (id.x < count)
    {
        instances[id.x].position += instances[id.x].delta;
    }
}
