// One pass per lobby wall; the texture and 6 indices are selected on the CPU.
Texture2D<float4> SkyboxTexture : register(t0);
SamplerState LinearWrapSampler : register(s0);

float4 main(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float3 color = SkyboxTexture.Sample(LinearWrapSampler, uv).rgb;
    return float4(color, 1.0f);
}
