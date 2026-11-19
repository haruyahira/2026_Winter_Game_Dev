#pragma once
#include <string>
#include <DxLib.h>
#include "../Component.h"
#include "../Magic/MagicData.h"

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

private:
    // 魔法陣用のリソース
    int magicBaseImg_;
    int magicMaskImg_;
    int pixelShader_;
    int vertexShader_;
    int constBuffer_;
    int vsConstBuffer_;
};