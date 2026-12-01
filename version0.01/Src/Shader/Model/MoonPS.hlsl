struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float4 Diffuse : COLOR0;
    float4 Specular : COLOR1;
    float2 TexCoords0 : TEXCOORD0;
    float2 TexCoords1 : TEXCOORD1;
};

struct PS_OUTPUT
{
    float4 Color0 : SV_TARGET0;
};

// DXライブラリの SetPSConstF はスロット b4 に送られる
cbuffer cbMoon : register(b4)
{
    float4 g_MoonColor; // rgb: 月の基本色（黄白色）, a: 全体の明るさ
};

PS_OUTPUT main(PS_INPUT input)
{
    PS_OUTPUT output;

    // 万が一定数バッファが 0 の場合のデフォルト値（黄白色）
    float4 moonCol = (g_MoonColor.a > 0.001f) ? g_MoonColor : float4(1.0f, 0.90f, 0.65f, 1.05f);

    // 中心を (0, 0)、ポリゴン端を 1.0 とする座標
    float2 uv = input.TexCoords0 * 2.0f - 1.0f;
    float dist = length(uv);

    // ポリゴン四隅の角ばりを完全に消すフェード
    float edgeFade = saturate(1.0f - smoothstep(0.45f, 1.0f, dist));

    // 月本体の半径（全体の 20% サイズにし、外側を光の広がりに使う）
    float moonRadius = 0.20f;
    float disc = 1.0f - smoothstep(moonRadius - 0.012f, moonRadius + 0.008f, dist);

    // 球体らしい立体感（中心が明るく、フチに向かってわずかに落ち着く周縁減光）
    float rNorm = saturate(dist / moonRadius);
    float limb = lerp(1.0f, 0.78f, rNorm * rNorm);

    // 内側の強い光彩（月の輪郭からじわっと滲む光）
    float innerGlow = exp(-max(dist - moonRadius, 0.0f) * 5.0f) * 0.95f;
    
    // 外側の淡い大気ハロー（夜空に大きく溶け込む光）
    float outerHalo = exp(-dist * 2.0f) * 0.55f;

    float glow = (innerGlow + outerHalo) * edgeFade;

    // 「黄色よりの白色」と周囲の光彩を合成
    float3 centerTint = float3(1.0f, 0.97f, 0.88f);
    float3 rimTint = moonCol.rgb;

    float3 discColor = lerp(rimTint, centerTint, 1.0f - rNorm * 0.65f) * limb * disc;
    float3 haloColor = rimTint * glow;

    float3 finalColor = (discColor + haloColor) * moonCol.a;

    output.Color0 = float4(finalColor, 1.0f);
    return output;
}