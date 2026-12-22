#ifndef AABB_HLSL
#define AABB_HLSL

struct AABB
{
    float4 boundsMin;
    float4 boundsMax;
};

// Affine transform, including rotation, shear and negative scale.
AABB transformAABB(AABB bounds, float4x4 model)
{
    const float3 center = (bounds.boundsMin.xyz + bounds.boundsMax.xyz) * 0.5f;
    const float3 extent = (bounds.boundsMax.xyz - bounds.boundsMin.xyz) * 0.5f;
    const float3 worldCenter = mul(model, float4(center, 1.0f)).xyz;
    const float3 worldExtent = mul(abs((float3x3)model), extent);

    AABB result;
    result.boundsMin = float4(worldCenter - worldExtent, 0.0f);
    result.boundsMax = float4(worldCenter + worldExtent, 0.0f);
    return result;
}

#endif // AABB_HLSL
