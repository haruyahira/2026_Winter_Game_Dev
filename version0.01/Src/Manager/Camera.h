#pragma once
#include <DxLib.h>

#include "Common/Quaternion.h"

class Transform;

class Camera
{
public:
	// カメラスピード(度)
	static constexpr float SPEED = 1.0f;

	// マウス感度（ラジアン/ピクセル）
	static constexpr float MOUSE_SENSITIVITY = 0.0025f;

	// カメラクリップ：NEAR
	static constexpr float CAMERA_NEAR = 50.0f;

	// カメラクリップ：FAR
	static constexpr float CAMERA_FAR = 181000.0f;

	// カメラの初期座標・初期角度
	static constexpr VECTOR DEFAULT_CAMERA_POS = { 0.0f, 100.0f, -500.0f };
	static constexpr float DEFAULT_ANGLE_X_DEG = 15.0f;

	// 追従位置からカメラ位置までの相対座標
	static constexpr VECTOR LOCAL_F2C_POS = { 0.0f, 50.0f, -400.0f };

	// 追従位置から注視点までの相対座標
	static constexpr VECTOR LOCAL_F2T_POS = { 0.0f, 0.0f, 500.0f };

	// 一人称視点の目の高さ・注視点距離
	static constexpr VECTOR EYE_OFFSET = { 0.0f, 150.0f, 0.0f };
	static constexpr float TARGET_LOOK_DISTANCE = 100.0f;

	// フリーカメラ移動速度・ダッシュ倍率・基準FPS
	static constexpr float FREE_MOVE_BASE_SPEED = 15.0f;
	static constexpr float FREE_MOVE_DASH_MULT = 4.0f;
	static constexpr float BASE_FPS = 60.0f;

	// カメラのX回転上限度角
	static constexpr float LIMIT_X_UP_RAD = 60.0f * (DX_PI_F / 180.0f);
	static constexpr float LIMIT_X_DW_RAD = 30.0f * (DX_PI_F / 180.0f);

	// カメラモード
	enum class MODE
	{
		NONE,
		FIXED_POINT,
		FOLLOW,
		SELF_SHOT,
		FREE,
	};

	Camera(void);
	~Camera(void);

	void Init(void);
	void Update(void);
	void SetBeforeDraw(void);
	void Draw(void);

	// カメラ位置
	VECTOR GetPos(void) const;
	// カメラの操作角度
	VECTOR GetAngles(void) const;
	// カメラの注視点
	VECTOR GetTargetPos(void) const;

	// カメラ角度
	Quaternion GetQuaRot(void) const;
	// X回転を抜いたカメラ角度
	Quaternion GetQuaRotOutX(void) const;
	// カメラの前方方向
	VECTOR GetForward(void) const;

	// カメラモードの変更
	void ChangeMode(MODE mode);

	MODE GetMode(void) const;

	// 追従対象の設定
	void SetFollow(const Transform* follow);

	void SetActive(bool active) { isActive_ = active; }
	bool IsActive() const { return isActive_; }
	void SetPos(VECTOR pos) { pos_ = pos; }
	void SetAngles(VECTOR angles) { angles_ = angles; }

	bool isActive_;

private:
	// カメラが追従対象とするTransform
	const Transform* followTransform_;

	// カメラモード
	MODE mode_;

	// カメラの位置
	VECTOR pos_;

	// カメラ角度(rad)
	VECTOR angles_;

	// X軸回転が無い角度
	Quaternion rotOutX_;

	// カメラ角度
	Quaternion rot_;

	// 注視点
	VECTOR targetPos_;

	// カメラの上方向
	VECTOR cameraUp_;

	// マウス視点初期化フラグ
	bool isMouseInitialized_;

	// カメラを初期位置に戻す
	void SetDefault(void);

	// 追従対象との位置同期を取る
	void SyncFollow(void);

	// カメラ操作（マウス＆キー対応）
	void ProcessRot(void);
	void ProcessFreeMove(void);

	// モード別更新ステップ
	void SetBeforeDrawFixedPoint(void);
	void SetBeforeDrawFollow(void);
	void SetBeforeDrawSelfShot(void);
	void SetBeforeDrawFree(void);
};