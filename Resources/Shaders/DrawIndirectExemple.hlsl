
#include "ViewBuffer.hlsl"

StructuredBuffer<float4x4> worldMatrices : register(t0, space2);
SamplerState colorSampler : register(s1, space1);
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
struct DrawInstance
{
    uint textureIndex;
};
StructuredBuffer<DrawInstance> instances : register(t1, space2);
Texture2D<float4> colorTextures[MAX_TEXTURES] : register(t0, space1);
#else
Texture2D<float4> colorTexture : register(t0, space1);

struct PushConstants
{
    uint matrixIndex;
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

#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    const uint matrixIndex = drawIndex;
    output.materialIndex = instances[drawIndex].textureIndex;
#else
    const uint matrixIndex = pushConstants.matrixIndex;
#endif
    output.position = mul(viewProjection, mul(worldMatrices[matrixIndex], float4(input.position, 1.0f)));
    output.uv = input.uv;

    return output;
}

float4 PSMain(VSOutput input) : SV_TARGET0
{
#if defined(DRAW_INDIRECT_EXAMPLE_BINDLESS)
    const uint albedo = NonUniformResourceIndex(input.materialIndex);
    return colorTextures[albedo].Sample(colorSampler, input.uv);
#else
    return colorTexture.Sample(colorSampler, input.uv);
#endif
}
