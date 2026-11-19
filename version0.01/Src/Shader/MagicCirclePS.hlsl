struct PS_INPUT
{
    float4 pos : SV_POSITION;
    float4 dif : COLOR0;
    float4 spc : COLOR1;
    float2 uv : TEXCOORD0;
    float2 su : TEXCOORD1;
};

// C++側でデフォルト値（edgeWidth = 0.08f など）を確実にセットする前提
cbuffer cbParam : register(b1)
{
    float progress;
    float edgeWidth;
    float2 dummy;
    float4 edgeColor;
};

Texture2D texBase : register(t0);
SamplerState sampBase : register(s0);
Texture2D texMask : register(t1);
SamplerState sampMask : register(s1);

float4 main(PS_INPUT input) : SV_TARGET
{
    // ベースカラーの取得
    float4 color = texBase.Sample(sampBase, input.uv) * input.dif;

    // アルファが完全に0ならピクセル破棄 (Early-Zやオーバードロー対策)
    clip(color.a - 0.01f);

    // 中心からの距離 (0.0=中心, 1.0=円のフチ)
    float2 centered = input.uv - float2(0.5f, 0.5f);
    float dist = length(centered) * 2.0f;
    
    // 円の外側はアルファを滑らかに削ってジャギを防ぐ (アンチエイリアス)
    float circleAlpha = 1.0f - smoothstep(0.98f, 1.0f, dist);
    color.a *= circleAlpha;

    // マスク値の取得（プロジェクトの仕様に合わせてRかAか固定する。ここではRとする）
    float mask = texMask.Sample(sampMask, input.uv).r;

    // 現在の進行度（エッジ幅を考慮）
    float currentProg = progress * (1.0f + edgeWidth);

    // 進行度によるアルファマスク (クリップせずアルファに乗算して滑らかに消す)
    float alphaMask = step(mask, currentProg);
    color.a *= alphaMask;
    
    // エッジの光沢（グロウ）計算
    float diff = currentProg - mask;
    
    // diffが0〜edgeWidthの範囲にいるときだけ光らせる
    if (diff >= 0.0f && diff < edgeWidth)
    {
        // 1.0(最も光る) 〜 0.0(光らない) のグラデーション
        float intensity = 1.0f - (diff / edgeWidth);
        
        // 色の加算 (edgeColorはC++側で設定されている前提)
        color.rgb += edgeColor.rgb * (intensity * 2.5f);
    }

    // 乗算済みアルファ（Pre-multiplied Alpha）対応
    color.rgb *= color.a;

    // 最終的なアルファが0以下なら出力しない
    clip(color.a - 0.001f);

    return color;
}