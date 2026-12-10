#if defined(VULKAN)
[[vk::image_format("bgra8")]]
#endif
RWTexture2D<float4> outputTexture : register(u0);

float edge(float2 a, float2 b, float2 p)
{
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

[numthreads(8, 8, 1)]
void CSMain(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    uint width;
    uint height;
    outputTexture.GetDimensions(width, height);

    if (dispatchThreadID.x >= width || dispatchThreadID.y >= height)
        return;

    const float2 a = float2(0.5, 0.18);
    const float2 b = float2(0.18, 0.78);
    const float2 c = float2(0.82, 0.78);
    const float2 pixel = (float2(dispatchThreadID.xy) + 0.5) / float2(width, height);

    const float area = edge(a, b, c);
    const float3 barycentrics =
        float3(edge(b, c, pixel), edge(c, a, pixel), edge(a, b, pixel)) / area;

    if (all(barycentrics >= 0.0))
    {
        const float3 color = barycentrics.x * float3(1.0, 0.1, 0.1) +
                             barycentrics.y * float3(0.1, 1.0, 0.1) +
                             barycentrics.z * float3(0.1, 0.2, 1.0);
        outputTexture[dispatchThreadID.xy] = float4(color, 1.0);
    }
    else
    {
        outputTexture[dispatchThreadID.xy] = float4(0.035, 0.045, 0.075, 1.0);
    }
}
