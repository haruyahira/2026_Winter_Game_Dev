#include <DxLib.h>
#include <vector>
#include <cctype>
#include <cstring>
#include "../../../Application.h"
#include "../../../Manager/InputManager.h"
#include "../../../Utility/AsoUtility.h"
#include "../../Magic/MagicData.h"
#include "ChantSystem.h"

ChantSystem::ChantSystem(void)
	: isChanting_(false)
	, isFinished_(false)
	, typedText_("")
	, hintText_("【Enter/左ｸﾘｯｸ】発動 / 【Tab】取消\n(例: fire ball/water ball/thunder ball/wood ball)")
	, fontMain_(-1)
	, fontSub_(-1)
	, lastScreenHeight_(0)
	, lastTypeTime_(0)
	, stopThread_(false)
	, pendingText_(L"")
	, pendingRate_(2)
	, hasNewRequest_(false)
{
	for (int i = 0; i < 26; ++i)
	{
		letterSounds_[i] = -1;
	}

	// 音声処理＆事前キャッシュ生成スレッドを起動
	voiceThread_ = std::thread(&ChantSystem::VoiceThreadFunc, this);
}

ChantSystem::~ChantSystem(void)
{
	if (fontMain_ != -1) DeleteFontToHandle(fontMain_);
	if (fontSub_ != -1) DeleteFontToHandle(fontSub_);

	stopThread_ = true;
	voiceCv_.notify_one();
	if (voiceThread_.joinable())
	{
		voiceThread_.join();
	}

	for (int i = 0; i < 26; ++i)
	{
		if (letterSounds_[i] != -1)
		{
			DeleteSoundMem(letterSounds_[i]);
		}
	}
}

// ★SAPIを使ってメモリ上にWAVデータを自動生成し、DxLibのサウンドハンドルに変換する
void ChantSystem::GenerateAlphabetSounds(ISpVoice* pVoice)
{
	pVoice->SetRate(6); // 1文字ずつキレ良く発音させた状態で録音する

	for (int i = 0; i < 26; ++i)
	{
		if (stopThread_) break;

		ISpStream* pSpStream = nullptr;
		HRESULT hr = CoCreateInstance(CLSID_SpStream, NULL, CLSCTX_ALL, __uuidof(ISpStream), (void**)&pSpStream);
		if (SUCCEEDED(hr) && pSpStream)
		{
			IStream* pMemStream = nullptr;
			if (SUCCEEDED(CreateStreamOnHGlobal(NULL, TRUE, &pMemStream)))
			{
				// 22kHz 16bit Mono の標準的な軽量フォーマットを指定
				WAVEFORMATEX wfx = {};
				wfx.wFormatTag = WAVE_FORMAT_PCM;
				wfx.nChannels = 1;
				wfx.nSamplesPerSec = 22050;
				wfx.wBitsPerSample = 16;
				wfx.nBlockAlign = 2;
				wfx.nAvgBytesPerSec = 44100;

				if (SUCCEEDED(pSpStream->SetBaseStream(pMemStream, SPDFID_WaveFormatEx, &wfx)))
				{
					// 出力先をスピーカーではなくメモリに変更して合成
					pVoice->SetOutput(pSpStream, FALSE);
					wchar_t text[2] = { static_cast<wchar_t>(L'a' + i), L'\0' };
					pVoice->Speak(text, SPF_DEFAULT, NULL); // 同期処理でメモリへ一気に書き込む

					// 書き込まれたPCMデータのサイズを取得
					LARGE_INTEGER zero = {};
					ULARGE_INTEGER pos = {};
					pMemStream->Seek(zero, STREAM_SEEK_CUR, &pos);
					DWORD dataSize = static_cast<DWORD>(pos.QuadPart);

					HGLOBAL hGlobal = NULL;
					if (dataSize > 0 && SUCCEEDED(GetHGlobalFromStream(pMemStream, &hGlobal)))
					{
						void* pRawAudio = GlobalLock(hGlobal);
						if (pRawAudio)
						{
							// SAPIの先頭の無音（溜め）をカットして即座に音が鳴るようにトリミング
							short* samples = static_cast<short*>(pRawAudio);
							int totalSamples = dataSize / 2;
							int startSample = 0;
							for (int s = 0; s < totalSamples; ++s)
							{
								if (samples[s] > 400 || samples[s] < -400) // 波形が立ち上がる瞬間を探す
								{
									startSample = (s > 60) ? (s - 60) : 0;
									break;
								}
							}

							DWORD trimmedSize = (totalSamples - startSample) * 2;

							// メモリ上に44バイトのWAVファイルヘッダーを組み立てる
							std::vector<unsigned char> wavFile(44 + trimmedSize);
							std::memcpy(&wavFile[0], "RIFF", 4);
							DWORD fileSize = 36 + trimmedSize;
							std::memcpy(&wavFile[4], &fileSize, 4);
							std::memcpy(&wavFile[8], "WAVEfmt ", 8);
							DWORD fmtSize = 16;
							std::memcpy(&wavFile[16], &fmtSize, 4);
							std::memcpy(&wavFile[20], &wfx, 16);
							std::memcpy(&wavFile[36], "data", 4);
							std::memcpy(&wavFile[40], &trimmedSize, 4);
							std::memcpy(&wavFile[44], &samples[startSample], trimmedSize);

							// メモリ上のWAVイメージからDxLibのサウンドハンドルを直接生成！
							letterSounds_[i] = LoadSoundMemByMemImage(wavFile.data(), static_cast<int>(wavFile.size()));

							GlobalUnlock(hGlobal);
						}
					}
				}
				pMemStream->Release();
			}
			pSpStream->Release();
		}
	}

	// 出力先を通常のスピーカーに戻す（完成時の呪文読み上げ用）
	pVoice->SetOutput(NULL, TRUE);
}

void ChantSystem::VoiceThreadFunc(void)
{
	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	if (FAILED(hr)) return;

	ISpVoice* pVoice = nullptr;
	hr = CoCreateInstance(__uuidof(SpVoice), NULL, CLSCTX_ALL, __uuidof(ISpVoice), (void**)&pVoice);

	if (SUCCEEDED(hr) && pVoice)
	{
		// ★起動直後に裏で a〜z の音声をメモリに焼き付ける
		GenerateAlphabetSounds(pVoice);

		// ウォームアップ
		pVoice->Speak(L"", SPF_ASYNC | SPF_PURGEBEFORESPEAK, NULL);

		while (!stopThread_)
		{
			std::wstring textToSpeak;
			int rateToSet = 2;

			{
				std::unique_lock<std::mutex> lock(voiceMutex_);
				voiceCv_.wait(lock, [this] { return hasNewRequest_ || stopThread_; });

				if (stopThread_) break;

				textToSpeak = pendingText_;
				rateToSet = pendingRate_;
				hasNewRequest_ = false;
			}

			pVoice->SetRate(rateToSet);
			pVoice->Speak(textToSpeak.c_str(), SPF_ASYNC | SPF_PURGEBEFORESPEAK, NULL);
		}

		pVoice->Release();
	}

	CoUninitialize();
}

void ChantSystem::RequestSpeak(const std::wstring& text, int rate)
{
	std::lock_guard<std::mutex> lock(voiceMutex_);
	pendingText_ = text;
	pendingRate_ = rate;
	hasNewRequest_ = true;
	voiceCv_.notify_one();
}

void ChantSystem::UpdateFonts(int screenH)
{
	if (screenH == lastScreenHeight_ && fontMain_ != -1 && fontSub_ != -1) return;

	if (fontMain_ != -1) DeleteFontToHandle(fontMain_);
	if (fontSub_ != -1) DeleteFontToHandle(fontSub_);

	lastScreenHeight_ = screenH;

	int mainFontSize = static_cast<int>(screenH * 0.040f);
	if (mainFontSize < 22) mainFontSize = 22;

	int subFontSize = static_cast<int>(screenH * 0.022f);
	if (subFontSize < 14) subFontSize = 14;

	fontMain_ = CreateFontToHandle(NULL, mainFontSize, 4, DX_FONTTYPE_ANTIALIASING_EDGE_8X8);
	fontSub_ = CreateFontToHandle(NULL, subFontSize, 2, DX_FONTTYPE_ANTIALIASING_EDGE_4X4);
}

void ChantSystem::Start(void)
{
	isChanting_ = true;
	isFinished_ = false;
	typedText_ = "";
	lastTypeTime_ = GetNowCount();
	ClearInputCharBuf();
}

void ChantSystem::Cancel(void)
{
	isChanting_ = false;
	isFinished_ = false;
}

void ChantSystem::Update(void)
{
	if (!isChanting_) return;

	if (InputManager::GetInstance().IsTrgMouseLeft())
	{
		isFinished_ = true;
	}

	char c;
	char lastCharToSpeak = 0;

	while ((c = GetInputChar(TRUE)) != 0)
	{
		if (c == '\b')
		{
			if (!typedText_.empty()) typedText_.pop_back();
		}
		else if (c == '\r' || c == '\n')
		{
			isFinished_ = true;
			break;
		}
		else if (c >= 32 && c <= 126)
		{
			typedText_ += c;
			lastCharToSpeak = c;
		}
	}

	// 正しい呪文が入力された瞬間に自動で完了扱いにする
	std::string spell = GetNormalizedSpell();
	if (MagicDatabase::IsValidSpell(spell))
	{
		isFinished_ = true;

		// 鳴り残っている1文字の音をピタッと止めて、完成呪文を際立たせる
		for (int i = 0; i < 26; ++i)
		{
			if (letterSounds_[i] != -1) StopSoundMem(letterSounds_[i]);
		}

		std::wstring wSpell(spell.begin(), spell.end());
		std::wstring speakText = wSpell;
		if (spell == "zoltraak")
		{
			speakText = L"zohl track";
		}

		// 完成した呪文はSAPIでネイティブに一気に読み上げる
		RequestSpeak(speakText, 2);
	}
	else if (lastCharToSpeak != 0)
	{
		char lowerC = static_cast<char>(std::tolower(static_cast<unsigned char>(lastCharToSpeak)));
		if (lowerC >= 'a' && lowerC <= 'z')
		{
			int now = GetNowCount();
			int interval = now - lastTypeTime_;
			lastTypeTime_ = now;

			int idx = lowerC - 'a';
			if (letterSounds_[idx] != -1)
			{
				// 前の文字の音が鳴っていたら止めて、即座に次の文字を鳴らす（超高速連打でも混ざらない）
				for (int i = 0; i < 26; ++i)
				{
					if (letterSounds_[i] != -1 && CheckSoundMem(letterSounds_[i]) == 1)
					{
						StopSoundMem(letterSounds_[i]);
					}
				}

				// ★タイピング速度に応じて再生周波数（スピード）を動的に変える（基準: 22050Hz）
				int freq = 22050;
				if (interval < 80)
				{
					freq = 33000; // 超高速連打（約1.5倍速で超キレ良く発音）
				}
				else if (interval < 150)
				{
					freq = 27500; // 高速タイピング（約1.25倍速）
				}
				else if (interval < 250)
				{
					freq = 24000; // やや速い（約1.1倍速）
				}

				SetFrequencySoundMem(freq, letterSounds_[idx]);
				PlaySoundMem(letterSounds_[idx], DX_PLAYTYPE_BACK, TRUE);
			}
		}
	}
}

std::string ChantSystem::GetNormalizedSpell(void) const
{
	std::string normalized = "";
	for (char c : typedText_)
	{
		if (c != ' ')
		{
			normalized += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
		}
	}
	return normalized;
}

void ChantSystem::Draw(void)
{
	if (!isChanting_) return;

	int screenW = Application::GetScreenWidth();
	int screenH = Application::GetScreenHeight();

	UpdateFonts(screenH);

	int marginX = static_cast<int>(screenW * 0.03f);
	int boxLeft = marginX;
	int boxRight = screenW - marginX;
	int boxBottom = screenH - static_cast<int>(screenH * 0.04f);

	int boxHeight = static_cast<int>(screenH * 0.18f);
	int boxTop = boxBottom - boxHeight;

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 200);
	DrawBox(boxLeft, boxTop, boxRight, boxBottom, GetColor(10, 15, 30), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

	DrawBox(boxLeft, boxTop, boxRight, boxBottom, GetColor(0, 220, 255), FALSE);
	DrawBox(boxLeft + 2, boxTop + 2, boxRight - 2, boxBottom - 2, GetColor(0, 120, 180), FALSE);

	int innerMargin = static_cast<int>(screenW * 0.02f);
	int inputLeft = boxLeft + innerMargin;
	int inputRight = boxRight - innerMargin;

	int inputTop = boxTop + static_cast<int>(boxHeight * 0.18f);
	int inputBottom = boxTop + static_cast<int>(boxHeight * 0.58f);

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, 220);
	DrawBox(inputLeft, inputTop, inputRight, inputBottom, GetColor(0, 0, 0), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	DrawBox(inputLeft, inputTop, inputRight, inputBottom, GetColor(80, 200, 255), FALSE);

	bool showCursor = ((GetNowCount() / 400) % 2) == 0;
	std::string text1 = "SPELL CHANT :  " + typedText_ + (showCursor ? "_" : " ");

	int mainFontH = static_cast<int>(screenH * 0.040f);
	int drawY1 = inputTop + ((inputBottom - inputTop) - mainFontH) / 2;
	int drawX1 = inputLeft + static_cast<int>(screenW * 0.015f);

	DrawStringToHandle(drawX1, drawY1, text1.c_str(), GetColor(0, 255, 255), fontMain_, GetColor(0, 40, 60));

	std::string hintStr = hintText_;
	std::vector<std::string> hintLines = AsoUtility::Split(hintStr, '\n');

	int drawY2 = inputBottom + static_cast<int>(boxHeight * 0.05f);
	int subFontH = GetFontSizeToHandle(fontSub_);

	for (size_t i = 0; i < hintLines.size(); ++i)
	{
		int width2 = GetDrawStringWidthToHandle(hintLines[i].c_str(), static_cast<int>(hintLines[i].length()), fontSub_);
		int drawX2 = (screenW / 2) - (width2 / 2);
		DrawStringToHandle(drawX2, drawY2 + i * (subFontH + 4), hintLines[i].c_str(), GetColor(220, 220, 220), fontSub_, GetColor(0, 0, 0));
	}
}