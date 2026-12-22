
#include "ViewBuffer.hlsl"

#include "mesh.hlsl"

StructuredBuffer<float4x4> models : register(t0, space2);
StructuredBuffer<DrawInstance> instances : register(t1, space2);
StructuredBuffer<MeshNode> MeshNodeBuffer : register(t2, space2);
SamplerState colorSampler : register(s1, space1);
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
#if defined(GPU_CULLING)
StructuredBuffer<uint> visibleInstanceIndices : register(t3, space2);
#endif
Texture2D<float4> colorTextures[] : register(t0, space1);
#else
Texture2D<float4> colorTexture : register(t0, space1);

struct PushConstants
{
    uint instanceIndex;
};

#include "PushConstants.hlsl"
#endif

struct VSInput
{
    float3 position : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    nointerpolation uint materialIndex : TEXCOORD1;
#endif
};

#if !defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
VSOutput VSMain(VSInput input)
#elif defined(VULKAN)
VSOutput VSMain(VSInput input, [[vk::builtin("DrawIndex")]] uint drawIndex : DRAW_INDEX)
#else
VSOutput VSMain(VSInput input, uint drawIndex : SV_StartInstanceLocation)
#endif
{
    VSOutput output;

#if defined(GPU_CULLING)
    const uint instanceIndex = visibleInstanceIndices[drawIndex];
#elif defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    const uint instanceIndex = drawIndex;
#else
    const uint instanceIndex = pushConstants.instanceIndex;
#endif

    const DrawInstance instance = instances[instanceIndex];
    const MeshNode node = MeshNodeBuffer[instance.meshNodeIndex];
    const float4 localPosition = mul(node.modelMatrixL, float4(input.position, 1.0f));
    output.position = mul(viewProjection, mul(models[instance.modelIndex], localPosition));
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    output.materialIndex = instance.textureIndex;
#endif
    output.uv = input.uv;

    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET0
{
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    return colorTextures[NonUniformResourceIndex(input.materialIndex)].Sample(colorSampler, input.uv);
#else
    return colorTexture.Sample(colorSampler, input.uv);
#endif
}
