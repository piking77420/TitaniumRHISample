
#include "ViewBuffer.hlsl"

struct PushConstants
{
    float4x4 instanceMatrix;
    float3 color;
    uint meshNodeIndex;
};

struct VSInput
{
    float3 position : TEXCOORD0;
};


#if defined(DIRECT_X12)
#define PUSH_CONSTANT_BINDING(registerIndex, spaceIndex) register(b##registerIndex, space##spaceIndex)
#define EXPAND_PUSH_CONSTANT_BINDING(registerIndex, spaceIndex) PUSH_CONSTANT_BINDING(registerIndex, spaceIndex)
ConstantBuffer<PushConstants> pushConstants
    : EXPAND_PUSH_CONSTANT_BINDING(PUSH_CONSTANT_REGISTER, PUSH_CONSTANT_SPACE);
#else
[[vk::push_constant]] PushConstants pushConstants;
#endif

float4 VSMain(VSInput input) : SV_POSITION
{
    return mul(viewProjection, mul(pushConstants.instanceMatrix, float4(input.position, 1.0f)));
}

float4 PSMain() : SV_TARGET0
{
    return float4(pushConstants.color, 1.0f);
}
