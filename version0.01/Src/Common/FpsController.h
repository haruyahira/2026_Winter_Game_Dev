#pragma once
#include <DxLib.h>

class FpsController
{
public:
	FpsController();
	void Update();
	void Draw();
	void Wait();

private:
	static constexpr int TARGET_FPS = 3144;
	static constexpr LONGLONG TARGET_FRAME_TIME_US = 1000000 / TARGET_FPS; // 1フレームの目標時間(マイクロ秒)

	LONGLONG fpsStartTime_;   // FPS計測用の開始時間
	LONGLONG frameStartTime_; // 1フレームの開始時間
	int count_;
	float fps_;
};