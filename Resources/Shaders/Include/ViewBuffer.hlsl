#ifndef VIEW_BUFFER_INCLUDE_HLSL
#define VIEW_BUFFER_INCLUDE_HLSL

#ifndef VIEW_BUFFER_BINDING
#define VIEW_BUFFER_BINDING b1
#endif

#ifndef VIEW_BUFFER_SPACE
#define VIEW_BUFFER_SPACE space0
#endif

#include "Frustum.hlsl"

cbuffer ViewBuffer : register(VIEW_BUFFER_BINDING, VIEW_BUFFER_SPACE)
{
	float4x4 view;
	float4x4 projection;
	float4x4 viewProjection;
    Frustum frustum;
};

#endif // VIEW_BUFFER_INCLUDE_HLSL