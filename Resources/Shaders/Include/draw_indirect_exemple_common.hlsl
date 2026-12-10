#ifndef DRAW_INDIRECT_EXEMPLE_COMMON_HLSL
#define DRAW_INDIRECT_EXEMPLE_COMMON_HLSL

#include "mesh.hlsl"

cbuffer TransformBuffer : register(b1)
{
    float4x4 wvp;
};


#endif // DRAW_INDIRECT_EXEMPLE_COMMON_HLSL