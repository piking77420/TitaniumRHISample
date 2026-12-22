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

struct DrawInstance
{
    uint modelIndex;
    uint meshNodeIndex;
    uint textureIndex;
    uint firstMeshSection;
    uint firstIndex;
    int baseVertex;
};

#endif // MESH_HLSL
