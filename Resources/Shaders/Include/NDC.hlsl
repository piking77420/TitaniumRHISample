#ifndef NDC_INCLUDE_HLSL
#define NDC_INCLUDE_HLSL

// Standard Z (Vulkan / D3D12): near = 0, far = 1.
static const float3 FrustumCorners[8] =
{
    // Near plane
    float3(-1, -1, 0),
    float3( 1, -1, 0),
    float3( 1,  1, 0),
    float3(-1,  1, 0),

    // Far plane
    float3(-1, -1, 1),
    float3( 1, -1, 1),
    float3( 1,  1, 1),
    float3(-1,  1, 1)
};

// Reversed Z (Vulkan / D3D12): near = 1, far = 0.
static const float3 FrustumCornersReversed[8] =
{
    // Near plane
    float3(-1, -1, 1),
    float3( 1, -1, 1),
    float3( 1,  1, 1),
    float3(-1,  1, 1),

    // Far plane
    float3(-1, -1, 0),
    float3( 1, -1, 0),
    float3( 1,  1, 0),
    float3(-1,  1, 0)
};

float3 getFrustumCorner(uint index, bool reversedZ)
{
    return reversedZ ? FrustumCornersReversed[index] : FrustumCorners[index];
}

static const uint FrustumIndices[24] =
{
    // Near plane
    0, 1, 1, 2, 2, 3, 3, 0,

    // Far plane
    4, 5, 5, 6, 6, 7, 7, 4,

    // Connecting edges
    0, 4, 1, 5, 2, 6, 3, 7
};

#endif // NDC_INCLUDE_HLSL
