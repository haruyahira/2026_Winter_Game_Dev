#pragma once
#include <DxLib.h>

class StageIntroComponent
{
public:
	// 1段階目（最初の1.5秒間）のカメラ時間・位置・角度
	static constexpr float FIRST_CAM_DURATION = 1.5f;
	static constexpr VECTOR FIRST_CAM_POS = { 11600.0f, 59000.0f, 133310.0f };
	static constexpr VECTOR FIRST_CAM_ANGLES = { 45.0f * (DX_PI_F / 180.0f), 0.0f, 0.0f };

	// 2段階目（1.5秒経過後～演出終了まで）のカメラ位置・角度
	static constexpr VECTOR SECOND_CAM_POS = { 0.0f, 3500.0f, 83000.0f };
	static constexpr VECTOR SECOND_CAM_ANGLES = { 12.0f * (DX_PI_F / 180.0f), 0.0f, 0.0f };

	// 月のRGB色遷移設定
	static constexpr float MOON_WEAK_DURATION = 0.5f;		// 薄い色の月で維持する時間（秒）
	static constexpr float MOON_FADE_DURATION = 0.25f;		// 薄い色から本来の色へ切り替わる時間（秒）
	static constexpr float MOON_WEAK_INTENSITY = 0.0f;		// 開始時の状態（0.0f = 薄い色, 1.0f = 本来の色）

	// 全演出完了後にプレイヤーカメラへ戻るまでの余韻時間（秒）
	static constexpr float AFTER_WAIT = 1.0f;

	// 毎フレーム Stage へ返す演出状態
	struct Output
	{
		bool isPlaying = false;				// 演出中かどうか
		bool shouldStartFlames = false;		// 炎の順次着火を開始すべきフレームか
		bool justFinished = false;			// 演出が今フレームで終了したか
		VECTOR camPos = { 0.0f, 0.0f, 0.0f };
		VECTOR camAngles = { 0.0f, 0.0f, 0.0f };
		float moonIntensity = 1.0f;			// 月の発光・色強度（0.0f ～ 1.0f）
	};

	StageIntroComponent(void);
	~StageIntroComponent(void);

	void Init(void);

	// ボス部屋進入演出を開始する
	void Start(void);

	// 演出を強制終了（スキップ）する
	void Stop(void);

	// 演出の進行更新（外部のディゾルブ完了・炎着火中フラグを受け取って進行する）
	Output Update(float dt, bool isDissolveComplete, bool isFlameIgniting);

	bool IsPlaying(void) const { return isPlaying_; }
	float GetMoonIntensity(void) const;

private:
	bool isPlaying_;
	bool hasStartedFlames_;
	float elapsedTimer_;
	float afterTimer_;
};