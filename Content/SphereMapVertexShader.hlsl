// Sphere-map teapot vertex shader (dynamic high-resolution sphere map).
//
// The original SphereMap.exe shader computed the reflection vector in world
// space against a static spheremap.bmp.  CubeMap.exe's dynamic Sphere fallback
// instead works in view space so the reflection stays attached to the
// view-oriented environment map.  This shader uses that view-space form; at
// the initial identity view rotation it is identical to the original effect.
cbuffer SphereMapConstants : register(b0)
{
    // CPU transposes every DirectXMath row-vector matrix before upload.
    float4x4 WorldView;       // world * view
    float4x4 WorldViewProj;   // world * view * projection
};

struct VSInput
{
    float3 Position : POSITION;
    float3 Normal   : NORMAL;
};

struct PSInput
{
    float4 Position : SV_POSITION;
    float2 UV       : TEXCOORD0;
};

PSInput main(VSInput input)
{
    PSInput output;

    float4 posView = mul(float4(input.Position, 1.0f), WorldView);
    float3 N = normalize(mul(input.Normal, (float3x3)WorldView));
    float3 V = normalize(-posView.xyz);
    float3 R = reflect(-V, N);

    // The original asm has no guard; clamp only against the exact pole so
    // that floating-point rounding cannot produce a NaN.
    float denom = sqrt(max(0.5f - 0.5f * R.z, 1e-5f));
    float2 uv;
    uv.x = R.x * 0.25f / denom + 0.5f;
    uv.y = -(R.y * 0.25f / denom + 0.5f);

    output.Position = mul(float4(input.Position, 1.0f), WorldViewProj);
    output.UV = uv;
    return output;
}
