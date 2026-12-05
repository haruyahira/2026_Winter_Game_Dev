cbuffer WaterVSBuffer : register(b4)
{
    matrix g_ViewProj;
};

// DXライブラリの VERTEX3DSHADER と完全に一致させる入力レイアウト
struct VS_INPUT
{
    float3 Position : POSITION0;
    float3 SubPosition : POSITION1;
    float3 Normal : NORMAL0;
    float3 Tangent : TANGENT0;
    float3 Binormal : BINORMAL0;
    float4 Diffuse : COLOR0;
    float4 Specular : COLOR1;
    float2 TexCoords0 : TEXCOORD0;
    float2 TexCoords1 : TEXCOORD1;
};

struct VS_OUTPUT
{
    float4 Position : SV_POSITION;
    float4 Diffuse : COLOR0;
    float4 Specular : COLOR1;
    float2 TexCoords0 : TEXCOORD0;
};

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    output.Position = mul(float4(input.Position, 1.0f), g_ViewProj);
    output.Diffuse = input.Diffuse;
    output.Specular = input.Specular;
    output.TexCoords0 = input.TexCoords0;
    return output;
}