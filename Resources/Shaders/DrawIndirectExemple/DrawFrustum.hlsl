
#include "NDC.hlsl"

#ifndef REVERSED_Z
#define REVERSED_Z 0
#endif

struct PushConstants
{
    float4x4 cloneClipToCurrentClip;
    float3 color;
};

#include "PushConstants.hlsl"

struct VSOutput
{
    float4 position : SV_POSITION;
};

VSOutput VSMain(uint vertexID : SV_VertexID)
{
    VSOutput output;

    const float3 ndc = getFrustumCorner(FrustumIndices[vertexID], REVERSED_Z != 0);
    output.position = mul(pushConstants.cloneClipToCurrentClip, float4(ndc, 1.0f));

    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET0
{
    return float4(pushConstants.color, 1.0f);
}
