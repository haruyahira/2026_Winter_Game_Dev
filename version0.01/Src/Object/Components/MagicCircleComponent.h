#pragma once
#include <string>

#include <DxLib.h>

#include "Component.h"

#include "Object/Magic/MagicData.h"

struct ShaderParam
{
    float progress;
    float edgeWidth;
    float dummy[2];
    float edgeColor[4];
};

struct VS_ShaderParam
{
    MATRIX matView;
    MATRIX matProj;
};

class MagicCircleComponent : public Component
{
public:
    MagicCircleComponent();
    ~MagicCircleComponent() override;

    void Init() override;
    void Draw() override;

    void DrawSpell(const std::string& spellName, float currentCastTime);
    void DrawAtFeet(VECTOR playerPos, float time);
    void DrawAtPosition(VECTOR pos, VECTOR dir, float time, float size, unsigned int color);

private:
    // 複数回生成されても毎回ディスクから読み込まないよう static で共有
    static int s_magicBaseImg_;
    static int s_magicMaskImg_;
    static int s_pixelShader_;
    static int s_vertexShader_;
    static int s_constBuffer_;
    static int s_vsConstBuffer_;
};