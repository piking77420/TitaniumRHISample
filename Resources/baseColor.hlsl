Texture2D<float4> colorTexture : register(t0, space1);
SamplerState colorSampler : register(s0, space1);

cbuffer TransformBuffer : register(b1)
{
    float4x4 wvp;
};

struct VSInput
{
    float3 position : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
};

struct VSOutput
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;

    output.position = mul(wvp, float4(input.position, 1.0f));
    output.uv = input.uv;

    return output;
}

float4 PSMain(VSOutput input, bool isFrontFace : SV_IsFrontFace) : SV_TARGET0
{
    float4 color = colorTexture.Sample(colorSampler, input.uv);
    
    return float4(color.rgb, color.a);
}