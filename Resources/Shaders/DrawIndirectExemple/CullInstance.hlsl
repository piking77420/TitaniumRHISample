#include "Frustum.hlsl"
#include "mesh.hlsl"

StructuredBuffer<MeshSection> MeshSectionBuffer : register(t0, space1);
StructuredBuffer<MeshNode> MeshNodeBuffer : register(t1, space1);

struct PushConstants
{
    Frustum frustum;
    uint instanceCount;
};

#include "PushConstants.hlsl"

struct DrawIndexedIndirectCommand
{
    uint indexCount;
    uint instanceCount;
    uint firstIndex;
    int vertexOffset;
    uint firstInstance;
};

StructuredBuffer<float4x4> models : register(t0, space0);
StructuredBuffer<DrawInstance> instances : register(t1, space0);

RWStructuredBuffer<uint> visibleInstanceIndices : register(u0, space2);
RWStructuredBuffer<uint> drawCount : register(u1, space2);
RWStructuredBuffer<DrawIndexedIndirectCommand> commands : register(u2, space2);

[numthreads(64, 1, 1)]
void CSMain(uint3 dispatchThreadID : SV_DispatchThreadID)
{
    const uint instanceIndex = dispatchThreadID.x;
    if (instanceIndex >= pushConstants.instanceCount)
        return;

    const DrawInstance instance = instances[instanceIndex];
    const MeshNode node = MeshNodeBuffer[instance.meshNodeIndex];
    const MeshSection section = MeshSectionBuffer[instance.firstMeshSection + node.meshSectionIndex];
    const AABB localBounds = {section.boundsMin, section.boundsMax};
    const float4x4 world = mul(models[instance.modelIndex], node.modelMatrixL);
    if (!intersectsFrustum(pushConstants.frustum, transformAABB(localBounds, world)))
        return;

    // The host limits the candidate count to the capacity of every output.
    uint slot;
    InterlockedAdd(drawCount[0], 1u, slot);
    visibleInstanceIndices[slot] = instanceIndex;

    DrawIndexedIndirectCommand command;
    command.indexCount = section.indexCount;
    command.instanceCount = 1;
    command.firstIndex = instance.firstIndex + section.firstIndex;
    command.vertexOffset = instance.baseVertex + section.vertexOffset;
    command.firstInstance = slot;
    commands[slot] = command;
}
