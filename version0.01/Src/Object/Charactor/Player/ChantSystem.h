#pragma once
#include <string>
#include <sapi.h>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>

class ChantSystem
{
public:
	ChantSystem(void);
	~ChantSystem(void);

	

	// 詠唱の開始と強制キャンセル
	void Start(void);
	void Cancel(void);

	// 毎フレームのタイピング判定
	void Update(void);

	// 画面下部に文字を表示する
	void Draw(void);

	// 状態の確認
	bool IsChanting(void) const { return isChanting_; }
	bool IsFinished(void) const { return isFinished_; }

	// 打ち込んだ呪文（文字列）を取得
	std::string GetTypedText(void) const { return typedText_; }

	// スペースを削除し、全て小文字に変換した「判定用の文字列」を取得する
	std::string GetNormalizedSpell(void) const;

	// シーンに合わせてヒントテキストを変更する
	void SetHintText(const std::string& hint) { hintText_ = hint; }

private:
	bool isChanting_;
	bool isFinished_;
	std::string typedText_;
	std::string hintText_;

	// 画面解像度に合わせて自動生成するフォントハンドル
	int fontMain_;
	int fontSub_;
	int lastScreenHeight_;

	int lastTypeTime_; // 前回キーを打った時間（ミリ秒）
	int letterSounds_[26]; // メモリ上に事前生成した a〜z の高速サウンドハンドル

	std::thread voiceThread_;
	std::mutex voiceMutex_;
	std::condition_variable voiceCv_;
	std::atomic<bool> stopThread_;
	std::wstring pendingText_;
	int pendingRate_;
	bool hasNewRequest_;

	void UpdateFonts(int screenH);
	void VoiceThreadFunc(void); // 裏で音声だけを処理するスレッド関数
	void RequestSpeak(const std::wstring& text, int rate); // 音声リクエスト関数
	void GenerateAlphabetSounds(ISpVoice* pVoice);
};