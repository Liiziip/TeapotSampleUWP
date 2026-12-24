// CubeMap.exe pass P0 (Cube technique): sample the dynamic cube map along the
// camera-space reflection vector.

TextureCube<float4> CubeMapTexture : register(t0);
SamplerState LinearClampSampler : register(s0);

struct PSInput
{
    float4 Position : SV_POSITION;
    float3 ViewPos : TEXCOORD0;
    float3 ViewNormal : TEXCOORD1;
};

float4 main(PSInput input) : SV_TARGET
{
    const float3 incident = normalize(input.ViewPos);
    const float3 normal = normalize(input.ViewNormal);
    const float3 reflected = reflect(incident, normal);
    const float3 color = CubeMapTexture.Sample(LinearClampSampler, reflected).rgb;
    return float4(color, 1.0f);
}
