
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


#include "PushConstants.hlsl"

float4 VSMain(VSInput input) : SV_POSITION
{
    return mul(viewProjection, mul(pushConstants.instanceMatrix, float4(input.position, 1.0f)));
}

float4 PSMain() : SV_TARGET0
{
    return float4(pushConstants.color, 1.0f);
}
