#ifndef MESH_HLSL
#define MESH_HLSL

	struct MeshSection
	{
		uint firstIndex;
		uint indexCount;
		int vertexOffset;
		uint padding;
		float4 boundsMin;
		float4 boundsMax;
	};

	struct MeshNode
	{
		float4x4 modelMatrixL;
		uint materialIndex;
		uint meshSectionIndex;
		uint2 padding;
	};

#ifndef MESH_BUFFER_SPACE
#define MESH_BUFFER_SPACE space2
#endif

StructuredBuffer<MeshSection> MeshSectionBuffer : register(t0, MESH_BUFFER_SPACE);
StructuredBuffer<MeshNode> MeshNodeBuffer : register(t1, MESH_BUFFER_SPACE);

#endif // MESH_HLSL
