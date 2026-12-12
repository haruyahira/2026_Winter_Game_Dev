#pragma once
#include <functional>
#include <memory>
#include <string>

#include "Object/Charactor/CharactorBase.h"
#include "Object/Components/MagicCircleComponent.h"
#include "Object/Magic/MagicBase.h"
#include "Utility/AsoUtility.h"

class PlayerControlComponent;
class StaffComponent;

class Player : public CharactorBase
{
public:
	struct ShaderParam
	{
		float progress;      // 進行度
		float edgeWidth;     // 境界線の幅
		float dummy[2];      // メモリの隙間を埋めるためのダミー
		float edgeColor[4];  // 境界線の色
	};

	// 頂点シェーダーへ送る行列データ
	struct VS_ShaderParam
	{
		MATRIX matView;
		MATRIX matProj;
	};

	// スピード
	static constexpr float WALK_SPEED = 50.0f;  // 歩きスピード
	static constexpr float RUN_SPEED = 95.0f;   // 走りスピード
	static constexpr float FLY_SPEED = 140.0f;  // 飛行時のスピード
	static constexpr float TIME_ROT = 1.0f;

	// ジャンプ
	static constexpr float POW_JUMP = 35.0f;    // ジャンプ力
	static constexpr float TIME_JUMP_IN = 0.5f;

	// 体力（HP）
	static constexpr float MAX_HP = 100.0f;            // 最大HP

	// 魔力（MP）
	static constexpr float MAX_MANA = 100.0f;          // 最大魔力
	static constexpr float MANA_REGEN_PER_SEC = 50.0f; // 自然回復量（毎秒）

	// モデルの基本設定
#ifdef _DEBUG
	static constexpr VECTOR INIT_POSITION = { 0.0f, 100.0f, 90000.0f };  // 初期座標
#else
	static constexpr VECTOR INIT_POSITION = { 0.0f, 100.0f, 0.0f };      // 初期座標
#endif

	static constexpr VECTOR INIT_AXIS = { 0.0f, 180.0f, 0.0f };      // 初期軸
	static constexpr float INIT_SCALE = 1.5f;                        // 初期スケール

	// 当たり判定
	static constexpr VECTOR CAPSULE_TOP = { 0.0f, 110.0f, 0.0f };
	static constexpr VECTOR CAPSULE_BOTTOM = { 0.0f, 30.0f, 0.0f };
	static constexpr float CAPSULE_RADIUS = 20.0f;

	// アニメーション再生速度・フレーム設定
	static constexpr float ANIM_SPEED_GROUND = 20.0f;
	static constexpr float ANIM_SPEED_AIR = 60.0f;
	static constexpr float ANIM_SPEED_FALLING = 80.0f;

	static constexpr float ANIM_JUMP_START = 13.0f;
	static constexpr float ANIM_JUMP_LOOP_START = 23.0f;
	static constexpr float ANIM_JUMP_LOOP_END = 25.0f;
	static constexpr float ANIM_JUMP_BLEND = 5.0f;
	static constexpr float ANIM_LANDING_START = 29.0f;
	static constexpr float ANIM_LANDING_END = 45.0f;

	// 魔法詠唱・照射キャンセル受付までの猶予時間（秒）
	static constexpr float BEAM_CANCEL_GRACE_TIME = 0.3f;

	// ステータスUIレイアウト・配色定数
	static constexpr int UI_BAR_X = 40;
	static constexpr int UI_BAR_W = 250;
	static constexpr int UI_BAR_H = 20;
	static constexpr int UI_HP_BAR_Y = 40;
	static constexpr int UI_MP_BAR_Y = 92;
	static constexpr int UI_TEXT_OFFSET_Y = 24;

	static constexpr float HP_RATIO_LOW = 0.25f;
	static constexpr float HP_RATIO_MID = 0.50f;

	static constexpr int COLOR_BAR_BG[3] = { 40, 40, 40 };
	static constexpr int COLOR_BAR_FRAME[3] = { 255, 255, 255 };
	static constexpr int COLOR_HP_HIGH[3] = { 60, 210, 90 };
	static constexpr int COLOR_HP_MID[3] = { 240, 200, 50 };
	static constexpr int COLOR_HP_LOW[3] = { 235, 60, 60 };
	static constexpr int COLOR_MP_BAR[3] = { 50, 150, 255 };
	static constexpr int COLOR_TEXT_NORMAL[3] = { 255, 255, 255 };
	static constexpr int COLOR_TEXT_WARN[3] = { 255, 100, 100 };

	enum class STATE
	{
		NONE,
		PLAY,
		CHANT,
		FLY,
		WARP_RESERVE,
		WARP_MOVE,
		DEAD,
		VICTORY,
		END
	};

	enum class ANIM_TYPE
	{
		IDLE,
		RUN,
		FAST_RUN,
		JUMP,
		WARP_PAUSE,
		FLY,
		FALLING,
		VICTORY
	};

	Player(void);
	~Player(void) override;

	void StartCasting(const std::string& spellName);
	void Update(void) override;
	void Draw(void) override;
	void SetSpawnFunc(std::function<void(std::unique_ptr<ActorBase>)> func);
	int GetCurrentAnimType(void) const;
	bool IsFastFlying(void) const;
	void SetPos(const VECTOR& pos);

	// 演出・イベント中の操作ロック
	void SetEventLocked(bool locked);
	bool IsEventLocked(void) const { return isEventLocked_; }

	// 体力（HP）操作
	float GetHp(void) const { return currentHp_; }
	float GetMaxHp(void) const { return maxHp_; }
	bool IsDead(void) const { return currentHp_ <= 0.0f; }
	void Damage(float amount);
	void Heal(float amount);

	// 魔力（MP）操作（不足時はHPを消費）
	float GetMana(void) const { return currentMana_; }
	float GetMaxMana(void) const { return maxMana_; }
	bool HasEnoughMana(float cost) const { return !IsDead() && (currentMana_ + currentHp_) > 0.0f; }
	bool ConsumeMana(float amount);
	void RecoverMana(float amount);

protected:
	void InitDetail(void) override;
	void OnLanding(void) override;

private:
	std::shared_ptr<PlayerControlComponent> controlComp_;
	std::shared_ptr<MagicCircleComponent> magicCircleComp_;
	std::shared_ptr<StaffComponent> staffComp_;  // 武器（魔法の杖）

	std::function<void(std::unique_ptr<ActorBase>)> spawnActorFunc_;

	// 詠唱管理用
	bool isCasting_;
	float currentCastTime_;
	std::string castingSpell_;

	// 構え（ADS）状態管理用
	bool isAiming_;

	// 演出・イベント中の操作ロック
	bool isEventLocked_;

	// 体力（HP）
	float maxHp_;
	float currentHp_;

	// 魔力（MP）
	float maxMana_;
	float currentMana_;

	void InitAnimation(void);
};