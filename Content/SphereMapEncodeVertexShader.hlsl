// Fullscreen-triangle vertex shader used to encode the dynamic view-oriented
// environment cube into the 1024x1024 RGBA8 sphere map.
// A tiny vertex buffer (three SkyboxVertex entries, reusing the skybox input
// layout) is bound by CaptureSphereMap() so this shader stays within the
// project's default vs_4_0_level_9_3 profile.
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
    output.Position = float4(input.Position, 1.0f);
    output.UV = input.UV;
    return output;
}
