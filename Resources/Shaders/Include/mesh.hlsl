#ifndef MESH_HLSL
#define MESH_HLSL

	struct MeshSection
	{
		uint firstIndex;
		uint indexCount;
		int vertexOffset;
		uint materialIndex;
	};

	struct MeshNode
	{
		float4x4 modelMatrixL;
		uint materialIndex;
		uint meshSectionIndex;
	};

StructuredBuffer<MeshSection> MeshSectionBuffer : register(t0, space2);
StructuredBuffer<MeshNode> MeshNodeBuffer : register(t1, space2);

#endif // MESH_HLSL