#include "StageIntroComponent.h"

#include <algorithm>

StageIntroComponent::StageIntroComponent(void)
	:
	isPlaying_(false),
	hasStartedFlames_(false),
	elapsedTimer_(0.0f),
	afterTimer_(0.0f)
{
}

StageIntroComponent::~StageIntroComponent(void)
{
}

void StageIntroComponent::Init(void)
{
	isPlaying_ = false;
	hasStartedFlames_ = false;
	elapsedTimer_ = 0.0f;
	afterTimer_ = 0.0f;
}

void StageIntroComponent::Start(void)
{
	isPlaying_ = true;
	hasStartedFlames_ = false;
	elapsedTimer_ = 0.0f;
	afterTimer_ = 0.0f;
}

void StageIntroComponent::Stop(void)
{
	isPlaying_ = false;
	hasStartedFlames_ = false;
	elapsedTimer_ = 0.0f;
	afterTimer_ = 0.0f;
}

StageIntroComponent::Output StageIntroComponent::Update(float dt, bool isDissolveComplete, bool isFlameIgniting)
{
	Output out;
	out.isPlaying = isPlaying_;
	out.moonIntensity = GetMoonIntensity();

	if (!isPlaying_)
	{
		return out;
	}

	// ディゾルブ完了直後にボス部屋の炎の順次着火トリガーを出す
	if (isDissolveComplete && !hasStartedFlames_)
	{
		hasStartedFlames_ = true;
		out.shouldStartFlames = true;
	}

	elapsedTimer_ += dt;

	// 最初の FIRST_CAM_DURATION 秒間は1段階目カメラ、それ以降は2段階目カメラを使用
	bool isFirstCamPhase = (elapsedTimer_ < FIRST_CAM_DURATION);
	out.camPos = isFirstCamPhase ? FIRST_CAM_POS : SECOND_CAM_POS;
	out.camAngles = isFirstCamPhase ? FIRST_CAM_ANGLES : SECOND_CAM_ANGLES;
	out.moonIntensity = GetMoonIntensity();

	// ディゾルブ完了 ＆ 炎の着火開始済み ＆ 全松明の着火完了 後、余韻時間待ってから終了通知を出す
	if (isDissolveComplete && hasStartedFlames_ && !isFlameIgniting)
	{
		afterTimer_ += dt;
		if (afterTimer_ >= AFTER_WAIT)
		{
			Stop();
			out.isPlaying = false;
			out.justFinished = true;
			out.moonIntensity = 1.0f;
		}
	}

	return out;
}

float StageIntroComponent::GetMoonIntensity(void) const
{
	if (!isPlaying_)
	{
		return 1.0f;
	}

	// 最初の MOON_WEAK_DURATION 秒間は薄い色の月を維持する
	if (elapsedTimer_ < MOON_WEAK_DURATION)
	{
		return MOON_WEAK_INTENSITY;
	}

	// その後 MOON_FADE_DURATION 秒かけて通常の月（1.0f）へ戻す
	float fadeElapsed = elapsedTimer_ - MOON_WEAK_DURATION;
	float t = (MOON_FADE_DURATION > 0.0f)
		? std::clamp(fadeElapsed / MOON_FADE_DURATION, 0.0f, 1.0f)
		: 1.0f;

	return MOON_WEAK_INTENSITY + (1.0f - MOON_WEAK_INTENSITY) * t;
}