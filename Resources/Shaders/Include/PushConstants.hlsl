#if defined(DIRECT_X12)
// Expand the numeric defines before forming HLSL register names.
#define PUSH_CONSTANT_BINDING_IMPL(index, spaceIndex) register(b##index, space##spaceIndex)
#define PUSH_CONSTANT_BINDING(index, spaceIndex) PUSH_CONSTANT_BINDING_IMPL(index, spaceIndex)
ConstantBuffer<PushConstants> pushConstants : PUSH_CONSTANT_BINDING(PUSH_CONSTANT_REGISTER, PUSH_CONSTANT_SPACE);
#undef PUSH_CONSTANT_BINDING
#undef PUSH_CONSTANT_BINDING_IMPL
#else
[[vk::push_constant]] PushConstants pushConstants;
#endif
