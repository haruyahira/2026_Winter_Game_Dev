#include "FpsController.h"

FpsController::FpsController()
	: fpsStartTime_(GetNowHiPerformanceCount())
	, frameStartTime_(GetNowHiPerformanceCount())
	, count_(0)
	, fps_(0.0f)
{
}

void FpsController::Update()
{
	LONGLONG now = GetNowHiPerformanceCount();

	if (count_ == 0)
	{
		fpsStartTime_ = now;
	}

	count_++;

	// 1秒（1,000,000マイクロ秒）ごとにFPS表示値を更新
	LONGLONG elapsed = now - fpsStartTime_;
	if (elapsed >= 1000000)
	{
		fps_ = (count_ * 1000000.0f) / static_cast<float>(elapsed);
		count_ = 0;
		fpsStartTime_ = now;
	}
}

void FpsController::Draw()
{
	DrawFormatString(10, 10, GetColor(255, 255, 255), "FPS: %.1f", fps_);
}

void FpsController::Wait()
{
	LONGLONG now = GetNowHiPerformanceCount();
	LONGLONG tookTime = now - frameStartTime_;
	LONGLONG waitTime = TARGET_FRAME_TIME_US - tookTime;

	if (waitTime > 0)
	{
		// 残り時間が2ミリ秒以上ある間はSleep（WaitTimer）でCPU/GPUを休ませる
		if (waitTime > 2000)
		{
			WaitTimer(static_cast<int>((waitTime - 1500) / 1000));
		}

		// 最後の端数（約1.5ミリ秒未満）だけ精密に待機して144.0FPSに合わせる
		while (GetNowHiPerformanceCount() - frameStartTime_ < TARGET_FRAME_TIME_US)
		{
		}
	}

	frameStartTime_ = GetNowHiPerformanceCount();
}