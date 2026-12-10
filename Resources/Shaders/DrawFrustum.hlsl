
#include "NDC.hlsl"

struct PushConstants
{
    float4x4 cloneClipToCurrentClip;
    float3 color;
};

#if defined(DIRECT_X12)
ConstantBuffer<PushConstants> pushConstants : register(PUSH_CONSTANT_REGISTER, PUSH_CONSTANT_SPACE);
#else
[[vk::push_constant]] PushConstants pushConstants;
#endif

struct VSOutput
{
    float4 position : SV_POSITION;
};

VSOutput VSMain(uint vertexID : SV_VertexID)
{
    VSOutput output;

    const float3 ndc = FrustumCorners[FrustumIndices[vertexID]];
    output.position = mul(pushConstants.cloneClipToCurrentClip, float4(ndc, 1.0f));

    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET0
{
    return float4(pushConstants.color, 1.0f);
}
