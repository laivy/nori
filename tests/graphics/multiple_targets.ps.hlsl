struct pixel_output
{
    float4 color0 : SV_Target0;
    float4 color1 : SV_Target1;
};

pixel_output main()
{
    const float4 color = float4(1.0, 0.0, 0.0, 1.0);
    pixel_output output;
    output.color0 = color;
    output.color1 = color;
    return output;
}
