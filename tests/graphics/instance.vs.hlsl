struct instance
{
    float2 position;
    float2 delta;
};

StructuredBuffer<instance> instances : register(t0);

float4 main(uint index : SV_InstanceID) : SV_Position
{
    return float4(instances[index].position, 0.0, 1.0);
}
