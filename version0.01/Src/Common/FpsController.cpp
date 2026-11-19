#include "FpsController.h"
#include <DxLib.h>

FpsController::FpsController()
	: startTime_(0), count_(0), fps_(0.0f)
{
}

void FpsController::Update()
{
	// フレームを1回数える
	count_++; 

	// 今の時間を取得する
	int t = GetNowCount(); 

	// もし、前回の計測から「1000ミリ秒（1秒）」以上経っていたら計算
	if (t - startTime_ >= 1000) 
	{
		// FPS ＝ (進んだフレーム数 ÷ かかった時間) × 1000
		fps_ = (count_ * 1000.0f) / (t - startTime_);

		// 次の1秒の計測のためにリセット
		startTime_ = t;
		count_ = 0;
	}
}

void FpsController::Draw()
{
	// 左上に白色でFPSを描画
	DrawFormatString(10, 10, GetColor(255, 255, 255), "FPS: %.1f", fps_);
}