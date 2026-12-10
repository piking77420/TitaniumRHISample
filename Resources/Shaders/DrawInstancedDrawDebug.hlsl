#define MESH_BUFFER_SPACE space1
#include "mesh.hlsl"

cbuffer TransformBuffer : register(b1)
{
    float4x4 wvp;
};

struct PushConstants
{
    float3 color;
};

#if defined(DIRECT_X12)
#define PUSH_CONSTANT_BINDING(registerIndex, spaceIndex) register(b##registerIndex, space##spaceIndex)
#define EXPAND_PUSH_CONSTANT_BINDING(registerIndex, spaceIndex) PUSH_CONSTANT_BINDING(registerIndex, spaceIndex)
ConstantBuffer<PushConstants> pushConstants
    : EXPAND_PUSH_CONSTANT_BINDING(PUSH_CONSTANT_REGISTER, PUSH_CONSTANT_SPACE);
#else
[[vk::push_constant]] PushConstants pushConstants;
#endif

float4 VSMain(float3 unitCorner : TEXCOORD0, uint instanceID : SV_InstanceID) : SV_POSITION
{
    const MeshNode node = MeshNodeBuffer[instanceID];
    const MeshSection section = MeshSectionBuffer[node.meshSectionIndex];
    const float3 position = lerp(section.boundsMin.xyz, section.boundsMax.xyz, unitCorner);
    return mul(wvp, mul(node.modelMatrixL, float4(position, 1.0f)));
}

float4 PSMain() : SV_TARGET0
{
    return float4(pushConstants.color, 1.0f);
}
