#include "MagicCircleComponent.h"
#include <cmath>
#include "../../Manager/Camera.h"
#include "../../Manager/SceneManager.h"

int MagicCircleComponent::s_magicBaseImg_ = -1;
int MagicCircleComponent::s_magicMaskImg_ = -1;
int MagicCircleComponent::s_pixelShader_ = -1;
int MagicCircleComponent::s_vertexShader_ = -1;
int MagicCircleComponent::s_constBuffer_ = -1;
int MagicCircleComponent::s_vsConstBuffer_ = -1;

MagicCircleComponent::MagicCircleComponent()
{
}

MagicCircleComponent::~MagicCircleComponent()
{
    // 共有リソースのため個別のインスタンス破棄時には削除しない
}

void MagicCircleComponent::Init()
{
    // 初回のみロードしてキャッシュする（2回目以降はディスク読み込みゼロ）
    if (s_magicBaseImg_ == -1)
    {
        s_magicBaseImg_ = LoadGraph("Data/Image/MagicCircle.png");
    }
    if (s_magicMaskImg_ == -1)
    {
        s_magicMaskImg_ = LoadGraph("Data/Image/MaskSpiral.png");
    }
    if (s_pixelShader_ == -1)
    {
        s_pixelShader_ = LoadPixelShader("Data/Shader/MagicCirclePS.cso");
    }
    if (s_vertexShader_ == -1)
    {
        s_vertexShader_ = LoadVertexShader("Data/Shader/MagicCircleVS.cso");
    }
    if (s_constBuffer_ == -1)
    {
        s_constBuffer_ = CreateShaderConstantBuffer(sizeof(ShaderParam));
    }
    if (s_vsConstBuffer_ == -1)
    {
        s_vsConstBuffer_ = CreateShaderConstantBuffer(sizeof(VS_ShaderParam));
    }
}

void MagicCircleComponent::Draw()
{
}

void MagicCircleComponent::DrawSpell(const std::string& spellName, float currentCastTime)
{
    if (!MagicDatabase::IsValidSpell(spellName)) return;

    MagicData mData = MagicDatabase::GetData(spellName);

    VECTOR cPos, cTarget, cUp, cDir, cRight;

    cPos = mainCamera.GetPos();
    cTarget = mainCamera.GetTargetPos();
    cDir = VNorm(VSub(cTarget, cPos));

    VECTOR tempUp = VGet(0.0f, 1.0f, 0.0f);
    cRight = VNorm(VCross(tempUp, cDir));
    cUp = VNorm(VCross(cDir, cRight));

    float rotAngle = currentCastTime * DX_PI_F * 0.1f;

    MATRIX rotMat = MGetRotAxis(cDir, rotAngle);
    cRight = VTransform(cRight, rotMat);
    cUp = VTransform(cUp, rotMat);

    float forwardOffset = mData.circleDistance;
    VECTOR centerPos = VAdd(cPos, VScale(cDir, forwardOffset));

    float size = mData.circleSize;
    VECTOR vTR = VAdd(centerPos, VAdd(VScale(cRight, size), VScale(cUp, size)));
    VECTOR vTL = VAdd(centerPos, VAdd(VScale(cRight, -size), VScale(cUp, size)));
    VECTOR vBR = VAdd(centerPos, VAdd(VScale(cRight, size), VScale(cUp, -size)));
    VECTOR vBL = VAdd(centerPos, VAdd(VScale(cRight, -size), VScale(cUp, -size)));

    VERTEX3DSHADER vert[6];
    memset(vert, 0, sizeof(vert));
    int r, g, b;
    GetColor2(mData.circleColor, &r, &g, &b);
    COLOR_U8 col = GetColorU8(r, g, b, 255);

    for (int i = 0; i < 6; i++)
    {
        vert[i].spos = { 0.0f, 0.0f, 0.0f, 1.0f };
        vert[i].norm = VGet(0.0f, 0.0f, -1.0f);
        vert[i].tan = VGet(1.0f, 0.0f, 0.0f);
        vert[i].binorm = VGet(0.0f, 1.0f, 0.0f);
        vert[i].dif = col;
        vert[i].spc = GetColorU8(0, 0, 0, 0);
    }

    vert[0].pos = vTL; vert[0].u = 0.0f; vert[0].v = 0.0f; vert[0].su = 0.0f; vert[0].sv = 0.0f;
    vert[1].pos = vTR; vert[1].u = 1.0f; vert[1].v = 0.0f; vert[1].su = 1.0f; vert[1].sv = 0.0f;
    vert[2].pos = vBL; vert[2].u = 0.0f; vert[2].v = 1.0f; vert[2].su = 0.0f; vert[2].sv = 1.0f;
    vert[3].pos = vTR; vert[3].u = 1.0f; vert[3].v = 0.0f; vert[3].su = 1.0f; vert[3].sv = 0.0f;
    vert[4].pos = vBR; vert[4].u = 1.0f; vert[4].v = 1.0f; vert[4].su = 1.0f; vert[4].sv = 1.0f;
    vert[5].pos = vBL; vert[5].u = 0.0f; vert[5].v = 1.0f; vert[5].su = 0.0f; vert[5].sv = 1.0f;

    SetUseLighting(FALSE);
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(FALSE);
    SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
    SetUseBackCulling(FALSE);

    VS_ShaderParam* vsParam = static_cast<VS_ShaderParam*>(GetBufferShaderConstantBuffer(s_vsConstBuffer_));
    vsParam->matView = GetCameraViewMatrix();
    vsParam->matProj = GetCameraProjectionMatrix();
    UpdateShaderConstantBuffer(s_vsConstBuffer_);

    SetUseVertexShader(s_vertexShader_);
    SetShaderConstantBuffer(s_vsConstBuffer_, DX_SHADERTYPE_VERTEX, 2);

    float progress = currentCastTime / mData.castTime;
    if (progress > 0.99f) progress = 0.99f;

    ShaderParam* param = static_cast<ShaderParam*>(GetBufferShaderConstantBuffer(s_constBuffer_));
    param->progress = progress;
    param->edgeWidth = 0.08f;
    param->edgeColor[0] = r / 255.0f;
    param->edgeColor[1] = g / 255.0f;
    param->edgeColor[2] = b / 255.0f;
    param->edgeColor[3] = 1.0f;
    UpdateShaderConstantBuffer(s_constBuffer_);

    SetUsePixelShader(s_pixelShader_);
    SetShaderConstantBuffer(s_constBuffer_, DX_SHADERTYPE_PIXEL, 1);

    SetUseTextureToShader(0, s_magicBaseImg_);
    SetUseTextureToShader(1, s_magicMaskImg_);

    DrawPolygon3DToShader(vert, 2);

    SetUsePixelShader(-1);
    SetUseVertexShader(-1);
    SetUseTextureToShader(0, -1);
    SetUseTextureToShader(1, -1);

    SetUseBackCulling(TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);
}

void MagicCircleComponent::DrawAtFeet(VECTOR playerPos, float time)
{
    float rotAngle = time * DX_PI_F * 0.5f;
    float footSize = 150.0f;

    VECTOR cRight = VGet(1.0f, 0.0f, 0.0f);
    VECTOR cFront = VGet(0.0f, 0.0f, 1.0f);

    MATRIX rotMat = MGetRotY(rotAngle);
    cRight = VTransform(cRight, rotMat);
    cFront = VTransform(cFront, rotMat);

    VECTOR centerPos = playerPos;
    centerPos.y += 0.5f;

    VECTOR vTR = VAdd(centerPos, VAdd(VScale(cRight, footSize), VScale(cFront, footSize)));
    VECTOR vTL = VAdd(centerPos, VAdd(VScale(cRight, -footSize), VScale(cFront, footSize)));
    VECTOR vBR = VAdd(centerPos, VAdd(VScale(cRight, footSize), VScale(cFront, -footSize)));
    VECTOR vBL = VAdd(centerPos, VAdd(VScale(cRight, -footSize), VScale(cFront, -footSize)));

    VERTEX3DSHADER vert[6];
    memset(vert, 0, sizeof(vert));

    COLOR_U8 col = GetColorU8(150, 255, 200, 255);

    for (int i = 0; i < 6; i++)
    {
        vert[i].spos = { 0.0f, 0.0f, 0.0f, 1.0f };
        vert[i].norm = VGet(0.0f, 1.0f, 0.0f);
        vert[i].tan = VGet(1.0f, 0.0f, 0.0f);
        vert[i].binorm = VGet(0.0f, 0.0f, 1.0f);
        vert[i].dif = col;
        vert[i].spc = GetColorU8(0, 0, 0, 0);
    }

    vert[0].pos = vTL; vert[0].u = 0.0f; vert[0].v = 0.0f; vert[0].su = 0.0f; vert[0].sv = 0.0f;
    vert[1].pos = vTR; vert[1].u = 1.0f; vert[1].v = 0.0f; vert[1].su = 1.0f; vert[1].sv = 0.0f;
    vert[2].pos = vBL; vert[2].u = 0.0f; vert[2].v = 1.0f; vert[2].su = 0.0f; vert[2].sv = 1.0f;
    vert[3].pos = vTR; vert[3].u = 1.0f; vert[3].v = 0.0f; vert[3].su = 1.0f; vert[3].sv = 0.0f;
    vert[4].pos = vBR; vert[4].u = 1.0f; vert[4].v = 1.0f; vert[4].su = 1.0f; vert[4].sv = 1.0f;
    vert[5].pos = vBL; vert[5].u = 0.0f; vert[5].v = 1.0f; vert[5].su = 0.0f; vert[5].sv = 1.0f;

    SetUseLighting(FALSE);
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(FALSE);
    SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
    SetUseBackCulling(FALSE);

    VS_ShaderParam* vsParam = static_cast<VS_ShaderParam*>(GetBufferShaderConstantBuffer(s_vsConstBuffer_));
    vsParam->matView = GetCameraViewMatrix();
    vsParam->matProj = GetCameraProjectionMatrix();
    UpdateShaderConstantBuffer(s_vsConstBuffer_);

    SetUseVertexShader(s_vertexShader_);
    SetShaderConstantBuffer(s_vsConstBuffer_, DX_SHADERTYPE_VERTEX, 2);

    ShaderParam* param = static_cast<ShaderParam*>(GetBufferShaderConstantBuffer(s_constBuffer_));
    param->progress = 1.0f;
    param->edgeWidth = 0.08f;
    param->edgeColor[0] = 0.2f;
    param->edgeColor[1] = 0.8f;
    param->edgeColor[2] = 1.0f;
    param->edgeColor[3] = 1.0f;
    UpdateShaderConstantBuffer(s_constBuffer_);

    SetUsePixelShader(s_pixelShader_);
    SetShaderConstantBuffer(s_constBuffer_, DX_SHADERTYPE_PIXEL, 1);
    SetUseTextureToShader(0, s_magicBaseImg_);
    SetUseTextureToShader(1, s_magicMaskImg_);

    DrawPolygon3DToShader(vert, 2);

    SetUsePixelShader(-1);
    SetUseVertexShader(-1);
    SetUseTextureToShader(0, -1);
    SetUseTextureToShader(1, -1);

    SetUseBackCulling(TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);
}

void MagicCircleComponent::DrawAtPosition(VECTOR pos, VECTOR dir, float time, float size, unsigned int color)
{
    VECTOR nDir = VNorm(dir);

    VECTOR tempUp = (std::fabs(nDir.y) > 0.99f) ? VGet(0.0f, 0.0f, 1.0f) : VGet(0.0f, 1.0f, 0.0f);
    VECTOR right = VNorm(VCross(tempUp, nDir));
    VECTOR up = VNorm(VCross(nDir, right));

    float rotAngle = time * DX_PI_F * 0.4f;
    MATRIX rotMat = MGetRotAxis(nDir, rotAngle);
    right = VTransform(right, rotMat);
    up = VTransform(up, rotMat);

    VECTOR centerPos = VAdd(pos, VScale(nDir, 3.0f));

    VECTOR vTR = VAdd(centerPos, VAdd(VScale(right, size), VScale(up, size)));
    VECTOR vTL = VAdd(centerPos, VAdd(VScale(right, -size), VScale(up, size)));
    VECTOR vBR = VAdd(centerPos, VAdd(VScale(right, size), VScale(up, -size)));
    VECTOR vBL = VAdd(centerPos, VAdd(VScale(right, -size), VScale(up, -size)));

    VERTEX3DSHADER vert[6];
    memset(vert, 0, sizeof(vert));
    int r, g, b;
    GetColor2(color, &r, &g, &b);
    COLOR_U8 col = GetColorU8(r, g, b, 255);

    for (int i = 0; i < 6; i++)
    {
        vert[i].spos = { 0.0f, 0.0f, 0.0f, 1.0f };
        vert[i].norm = VScale(nDir, -1.0f);
        vert[i].tan = right;
        vert[i].binorm = up;
        vert[i].dif = col;
        vert[i].spc = GetColorU8(0, 0, 0, 0);
    }

    vert[0].pos = vTL; vert[0].u = 0.0f; vert[0].v = 0.0f; vert[0].su = 0.0f; vert[0].sv = 0.0f;
    vert[1].pos = vTR; vert[1].u = 1.0f; vert[1].v = 0.0f; vert[1].su = 1.0f; vert[1].sv = 0.0f;
    vert[2].pos = vBL; vert[2].u = 0.0f; vert[2].v = 1.0f; vert[2].su = 0.0f; vert[2].sv = 1.0f;
    vert[3].pos = vTR; vert[3].u = 1.0f; vert[3].v = 0.0f; vert[3].su = 1.0f; vert[3].sv = 0.0f;
    vert[4].pos = vBR; vert[4].u = 1.0f; vert[4].v = 1.0f; vert[4].su = 1.0f; vert[4].sv = 1.0f;
    vert[5].pos = vBL; vert[5].u = 0.0f; vert[5].v = 1.0f; vert[5].su = 0.0f; vert[5].sv = 1.0f;

    SetUseLighting(FALSE);
    SetUseZBuffer3D(TRUE);
    SetWriteZBuffer3D(FALSE);
    SetDrawBlendMode(DX_BLENDMODE_ADD, 255);
    SetUseBackCulling(FALSE);

    VS_ShaderParam* vsParam = static_cast<VS_ShaderParam*>(GetBufferShaderConstantBuffer(s_vsConstBuffer_));
    vsParam->matView = GetCameraViewMatrix();
    vsParam->matProj = GetCameraProjectionMatrix();
    UpdateShaderConstantBuffer(s_vsConstBuffer_);

    SetUseVertexShader(s_vertexShader_);
    SetShaderConstantBuffer(s_vsConstBuffer_, DX_SHADERTYPE_VERTEX, 2);

    float progress = time / 0.08f;
    if (progress > 0.99f) progress = 0.99f;

    ShaderParam* param = static_cast<ShaderParam*>(GetBufferShaderConstantBuffer(s_constBuffer_));
    param->progress = progress;
    param->edgeWidth = 0.08f;
    param->edgeColor[0] = r / 255.0f;
    param->edgeColor[1] = g / 255.0f;
    param->edgeColor[2] = b / 255.0f;
    param->edgeColor[3] = 1.0f;
    UpdateShaderConstantBuffer(s_constBuffer_);

    SetUsePixelShader(s_pixelShader_);
    SetShaderConstantBuffer(s_constBuffer_, DX_SHADERTYPE_PIXEL, 1);

    SetUseTextureToShader(0, s_magicBaseImg_);
    SetUseTextureToShader(1, s_magicMaskImg_);

    DrawPolygon3DToShader(vert, 2);

    SetUsePixelShader(-1);
    SetUseVertexShader(-1);
    SetUseTextureToShader(0, -1);
    SetUseTextureToShader(1, -1);

    SetUseBackCulling(TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    SetWriteZBuffer3D(TRUE);
    SetUseLighting(TRUE);
}