// Sphere-map pixel shader.
// The original effect uses texture stage 0 with ColorOp=SelectArg1,
// ColorArg1=Texture, linear filtering and wrap addressing.
Texture2D<float4> SphereMapTexture : register(t0);
SamplerState LinearWrapSampler : register(s0);

float4 main(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float3 color = SphereMapTexture.Sample(LinearWrapSampler, uv).rgb;
    return float4(color, 1.0f);
}
