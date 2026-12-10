

#include "draw_indirect_exemple_common.hlsl"

#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)

Texture2D<float4> colorTextures[] : register(t0, space1);
SamplerState colorSamplers[] : register(s0, space1);

#else

Texture2D<float4> colorTexture : register(t0, space1);
SamplerState colorSampler : register(s0, space1);

struct PushConstants
{
    uint meshNodeIndex;
};

[[vk::push_constant]] PushConstants pushConstants;

#endif

struct VSInput
{
    float3 position : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    [[vk::builtin("DrawIndex")]]
    uint drawIndex : DRAW_INDEX;
#endif
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;

#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    float4x4 localMeshNodeMatrix = MeshNodeBuffer[input.drawIndex].modelMatrixL;
#else
    float4x4 localMeshNodeMatrix = MeshNodeBuffer[pushConstants.meshNodeIndex].modelMatrixL;
#endif

    output.position = mul(wvp, mul(localMeshNodeMatrix, float4(input.position, 1.0f)));
    output.uv = input.uv;

    return output;
}

float4 PSMain(VSOutput input, bool isFrontFace : SV_IsFrontFace) : SV_TARGET0
{
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    float4 color = colorTextures[0].Sample(colorSamplers[0], input.uv);
#else
    float4 color = colorTexture.Sample(colorSampler, input.uv);
#endif

    return float4(color.rgb, color.a);
}
