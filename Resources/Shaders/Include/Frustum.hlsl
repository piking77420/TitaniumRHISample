#ifndef FRUSTUM_HLSL
#define FRUSTUM_HLSL

#include "AABB.hlsl"

struct Plane
{
    // xyz is the inward unit normal, w is d in dot(n, p) + d = 0.
    float4 normalAndDistance;
};

struct Frustum
{
    // left, right, bottom, top, near, far.
    Plane planes[6];
};

float signedDistance(Plane plane, float3 position)
{
    return dot(plane.normalAndDistance, float4(position, 1.0f));
}

// A box touching or crossing a plane remains visible.
bool intersectsFrustum(Frustum frustum, AABB bounds)
{
    [unroll]
    for (uint i = 0; i < 6; ++i)
    {
        const Plane plane = frustum.planes[i];
        const float3 normal = plane.normalAndDistance.xyz;
        const float3 positiveVertex = lerp(bounds.boundsMin.xyz, bounds.boundsMax.xyz, step(0.0f, normal));
        if (signedDistance(plane, positiveVertex) < 0.0f)
            return false;
    }
    return true;
}

#endif // FRUSTUM_HLSL
