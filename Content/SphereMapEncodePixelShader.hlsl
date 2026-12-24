// Inverse of the sphere-map UV mapping in SphereMapVertexShader.hlsl.
//
// Original mapping:  u = 0.5 + 0.25*R.x/d,  v = -(0.5 + 0.25*R.y/d),
// where d = sqrt(0.5 - 0.5*R.z).  For a texel (u,v) let p = (u,v) - 0.5,
// r2 = dot(p,p), d = sqrt(1 - 4*r2).  The unit reflection vector that maps
// to this texel is then R = (4*p.x*d, -4*p.y*d, 8*r2 - 1).  Outside the
// usable mirror disc (r2 > 0.25) the original shader can never sample, so a
// harmless pole direction is written there.
TextureCube<float4> EnvironmentCube : register(t0);
SamplerState LinearSampler : register(s0);

float4 main(float4 position : SV_POSITION, float2 uv : TEXCOORD0) : SV_TARGET
{
    float2 p = uv - 0.5f;
    float r2 = dot(p, p);
    float d = sqrt(max(1.0f - 4.0f * r2, 0.0f));
    float3 R = float3(4.0f * p.x * d, -4.0f * p.y * d, 8.0f * r2 - 1.0f);
    if (r2 > 0.25f)
    {
        R = float3(0.0f, 0.0f, -1.0f);
    }
    float3 color = EnvironmentCube.Sample(LinearSampler, R).rgb;
    return float4(color, 1.0f);
}
