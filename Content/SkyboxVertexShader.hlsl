// Fixed-function skybox replacement: the six lobby walls, textured with the
// original UVs. The world scale (10) and rotation-only view matrix are folded
// into WorldViewProj on the CPU, like the original skybox pass.
cbuffer SkyboxConstants : register(b0)
{
    // Transposed on upload, so this is the DirectXMath row-vector matrix:
    // multiply the position on the LEFT, like the original fixed-function pass.
    float4x4 WorldViewProj;
};

struct VSInput
{
    float3 Position : POSITION;
    float2 UV       : TEXCOORD0;
};

struct PSInput
{
    float4 Position : SV_POSITION;
    float2 UV       : TEXCOORD0;
};

PSInput main(VSInput input)
{
    PSInput output;
    output.Position = mul(float4(input.Position, 1.0f), WorldViewProj);
    output.UV = input.UV;
    return output;
}
