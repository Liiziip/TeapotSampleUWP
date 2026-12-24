// CubeMap.exe pass P0 (Cube technique) with a vertex shader replacement that
// produces the same camera-space reflection vector the fixed-function
// texcoord index CameraSpaceReflectionVector generated in D3D9.

cbuffer CubeMapConstants : register(b0)
{
    float4x4 WorldView;
    float4x4 WorldViewProj;
};

struct VSInput
{
    float3 Position : POSITION;
    float3 Normal : NORMAL;
};

struct PSInput
{
    float4 Position : SV_POSITION;
    float3 ViewPos : TEXCOORD0;
    float3 ViewNormal : TEXCOORD1;
};

PSInput main(VSInput input)
{
    PSInput output;
    float4 worldPos = mul(float4(input.Position, 1.0f), WorldView);
    output.Position = mul(float4(input.Position, 1.0f), WorldViewProj);
    output.ViewPos = worldPos.xyz;
    output.ViewNormal = mul(input.Normal, (float3x3)WorldView);
    return output;
}
