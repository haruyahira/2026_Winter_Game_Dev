#include "GameScene.h"

#include <algorithm>
#include <cmath>

#include <DxLib.h>

#include "Application.h"
#include "Manager/Camera.h"
#include "Manager/InputManager.h"
#include "Manager/NetworkManager.h"
#include "Manager/SceneManager.h"
#include "Object/Charactor/Enemy/BossEnemy.h"
#include "Object/Charactor/Enemy/Destroyer.h"
#include "Object/Charactor/Player/Player.h"
#include "Object/Common/Capsule.h"
#include "Object/Common/Collider.h"
#include "Object/Components/CapsuleColliderComponent.h"
#include "Object/Components/StatusComponent.h"
#include "Object/Magic/GenericMagic.h"
#include "Object/Magic/MagicBase.h"
#include "Object/Magic/MagicData.h"
#include "Object/Magic/NormalMagic.h"
#include "Object/Magic/ZoltraakMagic.h"
#include "Object/Stage/Stage.h"
#include "Utility/AsoUtility.h"

GameScene::GameScene(void)
	: player_(nullptr)
	, destroyer_(nullptr)
	, bossEnemy_(nullptr)
	, stage_(nullptr)
	, clearTimer_(0.0f)
	, isStageCleared_(false)
	, postScreenHandle_(-1)
	, speedEffectRatio_(0.0f)
	, speedEffectTime_(0.0f)
{
}

GameScene::~GameScene(void)
{
	ReleaseSpeedEffect();
	NetworkManager::GetInstance().Finalize();
}

void GameScene::Init(void)
{
	clearTimer_ = 0.0f;
	isStageCleared_ = false;

	// プレイヤー初期化と魔法などの動的アクター生成コールバック登録
	player_ = std::make_unique<Player>();
	player_->Init();
	player_->SetSpawnFunc([this](std::unique_ptr<ActorBase> actor) {
		this->dynamicActors_.push_back(std::move(actor));
		});

	// 破壊者
	/*destroyer_ = std::make_unique<Destroyer>();
	destroyer_->Init();*/

	// ケンタウロス（ボス敵）
	bossEnemy_ = std::make_unique<BossEnemy>();
	bossEnemy_->Init();

	// ステージ
	stage_ = std::make_unique<Stage>(*player_, *destroyer_, *bossEnemy_);
	stage_->Init();

	// ステージの初期設定
	stage_->ChangeStage(Stage::NAME::MAIN_PLANET);

	mainCamera.SetFollow(&player_->GetTransform());
	mainCamera.ChangeMode(Camera::MODE::FOLLOW);

	// スピード演出リソースの初期化
	InitSpeedEffect();

	// 通信開始
	//NetworkManager::GetInstance().Init();
}

void GameScene::Update(void)
{
	auto& net = NetworkManager::GetInstance();
	net.Update();

	InputManager& ins = InputManager::GetInstance();
	if (ins.IsTrgDown(KEY_INPUT_1))
	{
		net.Finalize();
		SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::TITLE);
		return;
	}

	float dt = SceneManager::GetInstance().GetDeltaTime();

	//skyDome_->Update();
	stage_->Update();
	player_->Update();

	// 飛行＋Shift押下時のスピード演出強度を滑らかに補間
	float targetRatio = (player_ && player_->IsFastFlying()) ? 1.0f : 0.0f;
	float lerpSpeed = (targetRatio > speedEffectRatio_) ? 5.0f : 7.0f;
	speedEffectRatio_ += (targetRatio - speedEffectRatio_) * (std::min)(1.0f, lerpSpeed * dt);
	if (speedEffectRatio_ < 0.001f) speedEffectRatio_ = 0.0f;
	speedEffectTime_ += dt;

	// 自分の座標・回転を送信（0.05秒に1回＝FPSに関係なく秒間20回に固定）
	static float syncTimer = 0.0f;
	syncTimer += dt;
	bool shouldSync = false;
	if (syncTimer >= 0.05f)
	{
		syncTimer = 0.0f;
		shouldSync = true;
	}

	if (shouldSync)
	{
		const auto& pTrans = player_->GetTransform();
		net.SendPlayerTransform(pTrans.pos, pTrans.rot);
	}

	// ボスの更新（ホスト権限モデル）
	if (net.IsHost())
	{
		// ホスト側だけAIを動かして位置・HPを管理する
		bossEnemy_->Update();

		auto bossStatus = bossEnemy_->GetComponent<StatusComponent>();
		if (bossStatus)
		{
			// ゲストから届いたダメージを反映
			int guestDmg = net.ConsumePendingBossDamage();
			if (guestDmg > 0)
			{
				bossStatus->TakeDamage(guestDmg);
			}

			// ボスの最新座標・回転・HPをゲストへ送信
			if (shouldSync)
			{
				const auto& bTrans = bossEnemy_->GetTransform();
				net.SendBossState(bTrans.pos, bTrans.rot, bossStatus->GetHp());
			}
		}
	}
	else
	{
		// ゲスト側：ホストから届いた座標・回転・HPを反映
		if (net.HasBossSyncData())
		{
			const auto& bData = net.GetLatestBossData();
			auto& bTrans = const_cast<Transform&>(bossEnemy_->GetTransform());
			bTrans.pos = bData.pos;
			bTrans.rot = bData.rot;
			bTrans.Update();

			auto bossStatus = bossEnemy_->GetComponent<StatusComponent>();
			if (bossStatus)
			{
				int diff = bossStatus->GetHp() - bData.hp;
				if (diff > 0)
				{
					bossStatus->TakeDamage(diff);
				}
			}
		}
	}

	// 味方が撃った魔法を自分の画面にも生成する
	for (const auto& mPkt : net.ConsumePendingMagicSpawns())
	{
		std::string spell(mPkt.spellName);
		if (!MagicDatabase::IsValidSpell(spell)) continue;

		MagicData data = MagicDatabase::GetData(spell);
		std::unique_ptr<GenericMagic> magic;

		// 魔法の種類に応じたクラスを生成
		if (data.name == "zoltraak")
		{
			magic = std::make_unique<ZoltraakMagic>(data);
		}
		else if (data.name == "normalattack")
		{
			magic = std::make_unique<NormalMagic>(data);
		}
		else
		{
			magic = std::make_unique<GenericMagic>(data);
		}

		Transform spawnTrans{};
		spawnTrans.pos = mPkt.pos;
		float yaw = std::atan2(mPkt.dir.x, mPkt.dir.z);
		spawnTrans.quaRot = Quaternion::AngleAxis((double)yaw, AsoUtility::AXIS_Y);

		magic->Init();
		magic->SetRemote(true); // 見た目専用（二重ダメージ防止）
		magic->SetOwnerToken(mPkt.senderToken); // 誰の魔法かを記録
		magic->Fire(spawnTrans, mPkt.dir);
		dynamicActors_.push_back(std::move(magic));
	}

	// 味方が照射中のゾルトラークの位置・向きをリアルタイム更新する
	for (const auto& uPkt : net.ConsumePendingMagicUpdates())
	{
		for (auto& actor : dynamicActors_)
		{
			auto zoltraak = dynamic_cast<ZoltraakMagic*>(actor.get());
			if (zoltraak && zoltraak->IsRemote() && zoltraak->GetOwnerToken() == uPkt.senderToken)
			{
				zoltraak->SetRemoteTransform(uPkt.pos, uPkt.dir);
			}
		}
	}

	// 味方がゾルトラークを停止した通知を受け取ったら該当ビームを消す
	for (uint32_t endToken : net.ConsumePendingMagicEnds())
	{
		for (auto& actor : dynamicActors_)
		{
			auto magic = dynamic_cast<MagicBase*>(actor.get());
			if (magic && magic->IsRemote() && magic->GetOwnerToken() == endToken)
			{
				magic->Destroy();
			}
		}
	}

	// 発射中の全魔法の更新
	for (auto& actor : dynamicActors_)
	{
		actor->Update();
	}

	// ★追加：発射中のゾルトラークがあれば、その線分座標をステージの水面反射へ渡す
	bool hasActiveZoltraak = false;
	for (const auto& actor : dynamicActors_)
	{
		if (auto zoltraak = dynamic_cast<ZoltraakMagic*>(actor.get()))
		{
			if (zoltraak->CanHit())
			{
				stage_->SetWaterBeamReflection(
					true,
					zoltraak->GetOriginPos(),
					zoltraak->GetEndPos(),
					1.0f
				);
				hasActiveZoltraak = true;
				break;
			}
		}
	}
	if (!hasActiveZoltraak)
	{
		stage_->SetWaterBeamReflection(false, VGet(0.0f, 0.0f, 0.0f), VGet(0.0f, 0.0f, 0.0f), 0.0f);
	}

	// 魔法と敵の当たり判定
	CheckCollision();

	// 消滅した魔法をリストから削除
	for (auto it = dynamicActors_.begin(); it != dynamicActors_.end(); )
	{
		if ((*it)->isDestroy())
		{
			it = dynamicActors_.erase(it);
		}
		else
		{
			++it;
		}
	}

	// すべての敵（ボスと破壊者）を倒したら2秒後にクリア画面へ遷移！
	bool bossDead = (!bossEnemy_ || bossEnemy_->isDestroy());
	//bool zakoDead = (!destroyer_ || destroyer_->isDestroy());

	if (bossDead && /*zakoDead &&*/ !isStageCleared_)
	{
		clearTimer_ += dt;
		if (clearTimer_ >= 2.0f)
		{
			isStageCleared_ = true;
			net.Finalize();
			SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::CLEAR);
		}
	}
}

void GameScene::CheckCollision(void)
{
	EnemyBase* enemies[] = { bossEnemy_.get(), destroyer_.get() };

	for (auto& actor : dynamicActors_)
	{
		auto magic = dynamic_cast<MagicBase*>(actor.get());
		if (!magic || !magic->CanHit()) continue;

		VECTOR magicPos = magic->GetTransform().pos;
		float magicRadius = magic->GetCollisionRadius();

		// ビーム系魔法（ゾルトラーク / 一般攻撃）かどうかを判定
		auto zoltraak = dynamic_cast<ZoltraakMagic*>(magic);
		auto normalMagic = dynamic_cast<NormalMagic*>(magic);

		for (EnemyBase* enemy : enemies)
		{
			if (!enemy || enemy->isDestroy()) continue;

			auto capComp = enemy->GetComponent<CapsuleColliderComponent>();
			auto statusComp = enemy->GetComponent<StatusComponent>();
			if (!capComp || !capComp->GetCapsulePtr() || !statusComp) continue;

			const Capsule& cap = capComp->GetCapsule();
			bool isHit = false;

			if (zoltraak)
			{
				// ゾルトラーク（始点〜終点の線分）と敵カプセル（上端〜下端の線分）の最短距離で判定
				float dist = Segment_Segment_MinLength(
					zoltraak->GetOriginPos(), zoltraak->GetEndPos(),
					cap.GetPosTop(), cap.GetPosDown());
				isHit = (dist <= (magicRadius + cap.GetRadius()));
			}
			else if (normalMagic)
			{
				// 一般攻撃（始点〜終点の線分）と敵カプセル（上端〜下端の線分）の最短距離で判定
				float dist = Segment_Segment_MinLength(
					normalMagic->GetOriginPos(), normalMagic->GetEndPos(),
					cap.GetPosTop(), cap.GetPosDown());
				isHit = (dist <= (magicRadius + cap.GetRadius()));
			}
			else
			{
				// 従来の弾丸系魔法（Fireballなど）は点（球）と敵カプセルで判定
				isHit = AsoUtility::IsHitSphereCapsule(
					magicPos, magicRadius,
					cap.GetPosTop(), cap.GetPosDown(), cap.GetRadius());
			}

			if (isHit)
			{
				// 自分が撃った魔法のときだけダメージを適用（味方の魔法は見た目と爆発のみ）
				if (!magic->IsRemote())
				{
					if (NetworkManager::GetInstance().IsHost())
					{
						statusComp->TakeDamage(magic->GetDamage());
					}
					else
					{
						NetworkManager::GetInstance().SendBossDamage(magic->GetDamage());
					}
				}
				magic->OnHit();
				break;
			}
		}
	}
}

void GameScene::Draw(void)
{
	// 1. 3D空間は通常通りそのまま描画
	//skyDome_->Draw();
	stage_->Draw();

	player_->Draw();
	//destroyer_->Draw();
	bossEnemy_->Draw();

	// 発射中の魔法を描画
	for (auto& actor : dynamicActors_)
	{
		actor->Draw();
	}

	// 2. 高速飛行中のみ、ラジアルブラー＆集中線を描画
	if (speedEffectRatio_ > 0.001f)
	{
		DrawSpeedEffect();
	}

	// 3. UI描画
	int screenW = Application::GetScreenWidth();
	int screenH = Application::GetScreenHeight();

	int cx = screenW / 2;
	int cy = screenH / 2;

	int helpX = screenW - 260;
	DrawFormatString(helpX, 20, 0xFFFFFF, "移動  ：WASD");
	DrawFormatString(helpX, 45, 0xFFFFFF, "視点回転：マウス移動");
	DrawFormatString(helpX, 70, 0xFFFFFF, "ダッシュ：Shift");
	DrawFormatString(helpX, 95, 0xFFFFFF, "ジャンプ：SPACE");
	DrawFormatString(helpX, 120, 0xFFFFFF, "魔法詠唱：TAB");
	DrawFormatString(helpX, 145, 0xFFFFFF, "飛行魔法：Q");

	auto playerPos = player_->GetTransform().pos;

#ifdef _DEBUG
	DrawFormatString(20, 45, 0xffffff, "座標: X:%.1f Y:%.1f Z:%.1f", playerPos.x, playerPos.y, playerPos.z);
#endif

	auto& net = NetworkManager::GetInstance();
	const auto& remotes = net.GetRemotePlayers();
	DrawFormatString(20, 70, GetColor(255, 255, 0), "ONLINE: %s (%s) / 仲間: %d人 / %s",
		net.IsInRoom() ? "接続完了" : "接続中...",
		net.IsHost() ? "HOST" : "GUEST",
		(int)remotes.size(),
		net.GetLastError().c_str());

	if (!remotes.empty())
	{
		VECTOR rPos = remotes.begin()->second.pos;
		DrawFormatString(20, 95, GetColor(255, 255, 0), "仲間座標: X:%.1f Y:%.1f Z:%.1f", rPos.x, rPos.y, rPos.z);
	}

	if (clearTimer_ > 0.0f)
	{
		DrawFormatString(cx - 80, cy - 60, GetColor(255, 255, 0), "ALL ENEMIES DEFEATED!");
	}
}

void GameScene::InitSpeedEffect(void)
{
	int screenW = Application::GetScreenWidth();
	int screenH = Application::GetScreenHeight();

	postScreenHandle_ = MakeScreen(screenW, screenH, FALSE);
	speedEffectRatio_ = 0.0f;
	speedEffectTime_ = 0.0f;
}

void GameScene::DrawSpeedEffect(void)
{
	int screenW = Application::GetScreenWidth();
	int screenH = Application::GetScreenHeight();
	float cx = screenW * 0.5f;
	float cy = screenH * 0.5f;

	float strength = speedEffectRatio_ * speedEffectRatio_;

	// ★Effekseerが変更したDirect3D11の内部ステートをDXライブラリ2D描画用にリセット
	RefreshDxLibDirect3DSetting();

	SetUseZBuffer3D(FALSE);
	SetWriteZBuffer3D(FALSE);
	SetUseBackCulling(DX_CULLING_NONE);

	// ---------------------------------------------------------
	// 1. ラジアルブラー（画面中心から放射状に拡大重ね描き）
	// ---------------------------------------------------------
	if (postScreenHandle_ != -1)
	{
		GetDrawScreenGraph(0, 0, screenW, screenH, postScreenHandle_);

		const int BLUR_STEPS = 4;
		int alpha = static_cast<int>(40.0f * strength);
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);

		for (int i = 1; i <= BLUR_STEPS; ++i)
		{
			float scale = 1.0f + (0.015f * i * strength);
			float halfW = cx * scale;
			float halfH = cy * scale;
			DrawExtendGraphF(
				cx - halfW, cy - halfH,
				cx + halfW, cy + halfH,
				postScreenHandle_, FALSE);
		}
	}

	// ---------------------------------------------------------
	// 2. 集中線（自然な空気の流れ・風切りライン）
	// ---------------------------------------------------------
	const int LINE_COUNT = 72;
	float maxRadius = std::hypot(cx, cy) * 1.05f;
	float baseSafeRadius = (std::min)(cx, cy) * 0.42f;

	// ★透明度を大幅に下げて背景の暗さに馴染ませる（255 → 85）
	int lineAlpha = static_cast<int>(85.0f * strength);
	SetDrawBlendMode(DX_BLENDMODE_ADD, lineAlpha);
	unsigned int outerColor = GetColor(100, 195, 255); // 淡い魔力ブルー
	unsigned int coreColor = GetColor(180, 230, 255); // 控えめな白芯

	for (int i = 0; i < LINE_COUNT; ++i)
	{
		float hash1 = std::fmod(std::sin(i * 12.9898f) * 43758.5453f, 1.0f);
		if (hash1 < 0.0f) hash1 += 1.0f;
		float hash2 = std::fmod(std::sin(i * 78.233f) * 29413.123f, 1.0f);
		if (hash2 < 0.0f) hash2 += 1.0f;

		float progress = std::fmod(speedEffectTime_ * (3.2f + hash1 * 2.5f) + hash2, 1.0f);

		float baseAngle = (6.2831853f / LINE_COUNT) * i + (hash1 - 0.5f) * 0.05f;
		float cosA = std::cos(baseAngle);
		float sinA = std::sin(baseAngle);

		float perpX = -sinA;
		float perpY = cosA;

		// 開始位置をランダムに散らして「丸い境界線」を消す
		float safeRadius = baseSafeRadius * (0.85f + hash2 * 0.45f);
		float startR = safeRadius + progress * (maxRadius - safeRadius) * 0.75f;
		float endR = startR + (120.0f + hash2 * 200.0f) * strength;
		if (endR > maxRadius) endR = maxRadius;
		if (startR >= endR) continue;

		// 線の太さを半分以下にしてシャープにする
		float outerHalfWidth = (1.2f + hash1 * 2.0f) * strength;

		float x1 = cx + cosA * startR;
		float y1 = cy + sinA * startR;
		float x2 = cx + cosA * endR + perpX * outerHalfWidth;
		float y2 = cy + sinA * endR + perpY * outerHalfWidth;
		float x3 = cx + cosA * endR - perpX * outerHalfWidth;
		float y3 = cy + sinA * endR - perpY * outerHalfWidth;

		DrawTriangle(
			static_cast<int>(x1), static_cast<int>(y1),
			static_cast<int>(x2), static_cast<int>(y2),
			static_cast<int>(x3), static_cast<int>(y3),
			outerColor, TRUE);

		DrawLineAA(x1, y1, cx + cosA * endR, cy + sinA * endR, coreColor, 1.0f);
	}

	// 描画設定を元に戻す
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetUseBackCulling(DX_CULLING_LEFT);
	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(TRUE);
}

void GameScene::ReleaseSpeedEffect(void)
{
	if (postScreenHandle_ != -1)
	{
		DeleteGraph(postScreenHandle_);
		postScreenHandle_ = -1;
	}
}