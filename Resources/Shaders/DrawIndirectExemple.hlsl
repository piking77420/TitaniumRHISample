
#include "mesh.hlsl"
#include "ViewBuffer.hlsl"

#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS) 

struct PushConstants
{
    float4x4 model;
};

struct Material
{
    uint albedoTextureIndex;
};
StructuredBuffer<Material> MaterialBuffer : register(t1, space1);

Texture2D<float4> colorTextures[] : register(t0, space1);
SamplerState colorSamplers[] : register(s0, space1);

#else

Texture2D<float4> colorTexture : register(t0, space1);
SamplerState colorSampler : register(s0, space1);

struct PushConstants
{
    float4x4 model;
    uint meshNodeIndex;
};

#endif

#if defined(DIRECT_X12)
ConstantBuffer<PushConstants> pushConstants : register(PUSH_CONSTANT_REGISTER, PUSH_CONSTANT_SPACE);
#else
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
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    nointerpolation uint materialIndex : TEXCOORD1;
#endif
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;

#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    const MeshNode node = MeshNodeBuffer[input.drawIndex];
    output.materialIndex = node.materialIndex;
#else
    const MeshNode node = MeshNodeBuffer[pushConstants.meshNodeIndex];
#endif

    output.position = mul(viewProjection, mul(pushConstants.model, mul(node.modelMatrixL, float4(input.position, 1.0f))));
    output.uv = input.uv;

    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET0
{
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    const uint albedo = NonUniformResourceIndex(MaterialBuffer[input.materialIndex].albedoTextureIndex);
    return colorTextures[albedo].Sample(colorSamplers[albedo], input.uv);
#else
    return colorTexture.Sample(colorSampler, input.uv);
#endif
}
