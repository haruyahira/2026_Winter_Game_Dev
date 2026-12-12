#include "PhysicsComponent.h"

#include "CapsuleColliderComponent.h"

#include "Manager/SceneManager.h"
#include "Object/ActorBase.h"
#include "Object/Common/Capsule.h"
#include "Object/Common/Collider.h"
#include "Object/Stage/Planet.h"
#include "Utility/AsoUtility.h"

PhysicsComponent::PhysicsComponent(void)
	: speed_(0.0f)
	, moveDir_(AsoUtility::VECTOR_ZERO)
	, movePow_(AsoUtility::VECTOR_ZERO)
	, movedPos_(AsoUtility::VECTOR_ZERO)
	, jumpPow_(AsoUtility::VECTOR_ZERO)
	, isJump_(false)
	, gravHitPosDown_(AsoUtility::VECTOR_ZERO)
	, gravHitPosUp_(AsoUtility::VECTOR_ZERO)
	, isGravityEnabled_(true)
	, onLanding_(nullptr)
{
}

void PhysicsComponent::Update(void)
{
	if (!owner_) return;

	// 判定前に現在の座標・回転をカプセルへ反映させる
	owner_->transform_.Update();

	if (isGravityEnabled_)
	{
		CalcGravityPow();
	}

	Collision();

	owner_->transform_.Update();
}

void PhysicsComponent::CalcGravityPow(void)
{
	VECTOR dirGravity = AsoUtility::DIR_D;
	float gravityPow = Planet::DEFAULT_GRAVITY_POW;

	float deltaTime = SceneManager::GetInstance().GetDeltaTime();
	if (deltaTime > 0.025f) {
		deltaTime = 0.025f;
	}
	float dtScale = deltaTime * 60.0f;
	VECTOR gravity = VScale(dirGravity, gravityPow * dtScale);

	// ジャンプ力（落下速度）に重力を足して加速させる
	jumpPow_ = VAdd(jumpPow_, gravity);

	float dot = VDot(dirGravity, jumpPow_);
	// 一定速度以上は速くならない（終端速度）
	if (dot > 60.0f) // 最大落下速度
	{
		jumpPow_ = VScale(dirGravity, 60.0f);
	}
}

void PhysicsComponent::Collision(void)
{
	if (!owner_) return;

	// movedPos_の初期計算はCollisionCapsuleの中で（分割して）行う
	CollisionCapsule();
	CollisionGravity();

	owner_->transform_.pos = movedPos_;
}

namespace
{
	// ゼロベクトルに対する VNorm の誤動作（DXLibでは (-1,-1,-1) が返る）を防ぐ安全版
	VECTOR SafeNorm(const VECTOR& v)
	{
		if (VSquareSize(v) <= 0.000001f)
		{
			return VGet(0.0f, 0.0f, 0.0f);
		}
		return VNorm(v);
	}
}

void PhysicsComponent::CollisionCapsule(void)
{
	if (!owner_) return;
	auto colliderComp = owner_->GetComponent<CapsuleColliderComponent>();
	if (!colliderComp || !colliderComp->GetCapsulePtr())
	{
		movedPos_ = VAdd(owner_->transform_.pos, movePow_);
		return;
	}

	Capsule baseCap = colliderComp->GetCapsule();
	float radius = baseCap.GetRadius();
	VECTOR currentPos = owner_->transform_.pos;

	// =================================================================
	// 0. 移動前の初期めり込み解消（回転や前フレームの微小な重なりをリセット）
	// =================================================================
	for (const auto& c : colliderComp->GetColliders())
	{
		if (c.expired()) continue;

		Transform trans = Transform(owner_->transform_);
		trans.pos = currentPos;
		trans.Update();
		Capsule initCap(baseCap, trans);

		auto hits = MV1CollCheck_Capsule(c.lock()->modelId_, -1, initCap.GetPosTop(), initCap.GetPosDown(), radius);
		for (int i = 0; i < hits.HitNum; i++)
		{
			VECTOR normal = SafeNorm(hits.Dim[i].Normal);
			if (VSquareSize(normal) <= 0.000001f) continue;

			float pushStep = (radius * 0.1f > 0.5f) ? (radius * 0.1f) : 0.5f;
			for (int tryCnt = 0; tryCnt < 20; tryCnt++)
			{
				Transform checkTrans = Transform(owner_->transform_);
				checkTrans.pos = currentPos;
				checkTrans.Update();
				Capsule checkCap(baseCap, checkTrans);

				if (HitCheck_Capsule_Triangle(checkCap.GetPosTop(), checkCap.GetPosDown(), radius,
					hits.Dim[i].Position[0], hits.Dim[i].Position[1], hits.Dim[i].Position[2]))
				{
					currentPos = VAdd(currentPos, VScale(normal, pushStep));
				}
				else
				{
					break;
				}
			}
		}
		MV1CollResultPolyDimTerminate(hits);
	}

	// =================================================================
	// 1. 反復スイープ＆スライド（残りの移動量がなくなるまで最大4回繰り返す）
	// =================================================================
	VECTOR remainMove = movePow_;
	VECTOR capOffsets[3] = {
		AsoUtility::VECTOR_ZERO,
		VSub(baseCap.GetPosTop(), owner_->transform_.pos),
		VSub(baseCap.GetPosDown(), owner_->transform_.pos)
	};

	const int MAX_BOUNCES = 4;
	for (int bounce = 0; bounce < MAX_BOUNCES; ++bounce)
	{
		float remainLen = VSize(remainMove);
		if (remainLen <= 0.0001f)
		{
			break;
		}

		VECTOR moveDir = SafeNorm(remainMove);

		// 【A】線分判定（CCD）：現在の進行方向で最初にぶつかる壁までの安全距離を取得
		float minSafeLen = remainLen;
		bool lineHitAny = false;
		VECTOR closestLineNormal = AsoUtility::VECTOR_ZERO;

		for (const auto& c : colliderComp->GetColliders())
		{
			if (c.expired()) continue;
			int modelId = c.lock()->modelId_;

			for (int k = 0; k < 3; ++k)
			{
				VECTOR lineStart = VAdd(currentPos, capOffsets[k]);
				VECTOR lineEnd = VAdd(lineStart, VScale(moveDir, minSafeLen + radius));

				auto lineHit = MV1CollCheck_Line(modelId, -1, lineStart, lineEnd);
				if (lineHit.HitFlag == 1)
				{
					float hitDist = VSize(VSub(lineHit.HitPosition, lineStart)) - radius;
					if (hitDist < 0.0f) hitDist = 0.0f;

					if (hitDist <= minSafeLen)
					{
						minSafeLen = hitDist;
						lineHitAny = true;
						closestLineNormal = SafeNorm(lineHit.Normal);
					}
				}
			}
		}

		// 【B】安全距離までカプセル半径の半分ずつステップ移動して角や側面を判定
		float stepSize = (radius * 0.5f > 1.0f) ? (radius * 0.5f) : 1.0f;
		int stepCount = (int)(minSafeLen / stepSize) + 1;
		if (stepCount > 32) stepCount = 32;

		VECTOR safeMove = VScale(moveDir, minSafeLen);
		VECTOR stepVec = VScale(safeMove, 1.0f / (float)stepCount);

		bool capsuleHitOccurred = false;

		for (int step = 0; step < stepCount; ++step)
		{
			currentPos = VAdd(currentPos, stepVec);
			remainMove = VSub(remainMove, stepVec);

			for (const auto& c : colliderComp->GetColliders())
			{
				if (c.expired()) continue;

				Transform trans = Transform(owner_->transform_);
				trans.pos = currentPos;
				trans.Update();
				Capsule stepCap(baseCap, trans);

				auto hits = MV1CollCheck_Capsule(c.lock()->modelId_, -1, stepCap.GetPosTop(), stepCap.GetPosDown(), radius);

				if (hits.HitNum > 0)
				{
					capsuleHitOccurred = true;

					for (int i = 0; i < hits.HitNum; i++)
					{
						VECTOR normal = SafeNorm(hits.Dim[i].Normal);
						if (VSquareSize(normal) <= 0.000001f) continue;

						// めり込み押し戻し
						float pushStep = (radius * 0.1f > 0.5f) ? (radius * 0.1f) : 0.5f;
						for (int tryCnt = 0; tryCnt < 20; tryCnt++)
						{
							Transform checkTrans = Transform(owner_->transform_);
							checkTrans.pos = currentPos;
							checkTrans.Update();
							Capsule checkCap(baseCap, checkTrans);

							if (HitCheck_Capsule_Triangle(checkCap.GetPosTop(), checkCap.GetPosDown(), radius,
								hits.Dim[i].Position[0], hits.Dim[i].Position[1], hits.Dim[i].Position[2]))
							{
								currentPos = VAdd(currentPos, VScale(normal, pushStep));
							}
							else
							{
								break;
							}
						}

						// 残りの移動ベクトルを壁沿いにスライドさせる
						float dot = VDot(remainMove, normal);
						if (dot < 0.0f)
						{
							remainMove = VSub(remainMove, VScale(normal, dot));
						}
					}
				}
				MV1CollResultPolyDimTerminate(hits);
			}

			// カプセルが衝突したら一旦ステップを抜け、次の bounce ループで新しい方向の CCD からやり直す
			if (capsuleHitOccurred)
			{
				break;
			}
		}

		// カプセルがめり込む前に線分判定で手前停止した場合も、残りの移動量を壁沿いに曲げる
		if (!capsuleHitOccurred && lineHitAny && VSquareSize(closestLineNormal) > 0.000001f)
		{
			float dot = VDot(remainMove, closestLineNormal);
			if (dot < 0.0f)
			{
				remainMove = VSub(remainMove, VScale(closestLineNormal, dot));
			}
		}
	}

	movedPos_ = currentPos;
}

void PhysicsComponent::CollisionGravity(void)
{
	if (!owner_) return;
	auto colliderComp = owner_->GetComponent<CapsuleColliderComponent>();
	if (!colliderComp) return;

	if (!isGravityEnabled_)
	{
		jumpPow_ = AsoUtility::VECTOR_ZERO;
		return;
	}

	float deltaTime = SceneManager::GetInstance().GetDeltaTime();
	if (deltaTime > 0.025f) {
		deltaTime = 0.025f;
	}
	float dtScale = deltaTime * 60.0f;

	// 落下する「前」の座標を記憶しておく
	VECTOR oldPos = movedPos_;

	// 重力による移動を適用
	movedPos_ = VAdd(movedPos_, VScale(jumpPow_, dtScale));

	VECTOR dirGravity = AsoUtility::DIR_D;
	VECTOR dirUpGravity = AsoUtility::DIR_U;

	// カプセルの中心(transform_.pos)から「最下端」および「最上端」までの距離を算出
	float footOffset = 0.0f;
	float topOffset = 10.0f;
	if (colliderComp->GetCapsulePtr())
	{
		Capsule baseCap = colliderComp->GetCapsule();
		float radius = baseCap.GetRadius();
		footOffset = owner_->transform_.pos.y - (baseCap.GetPosDown().y - radius);
		topOffset = (baseCap.GetPosTop().y + radius) - owner_->transform_.pos.y;
		if (footOffset < 0.0f) footOffset = 0.0f;
		if (topOffset < 1.0f) topOffset = radius;
	}

	// 始点は「移動前の頭頂部」から飛ばすことで、床の裏側（地下）からレイが始まるのを防ぐ
	gravHitPosUp_ = VAdd(oldPos, VScale(dirUpGravity, topOffset));
	// 終点は「移動後の足元より少し下」まで伸ばす
	gravHitPosDown_ = VAdd(movedPos_, VScale(dirGravity, footOffset + 2.0f));

	// 複数の床コライダーがある場合でも「最も高い（手前の）床」で止める
	bool isHit = false;
	float minDistSq = 1e9f;
	VECTOR closestHitPos = AsoUtility::VECTOR_ZERO;

	for (const auto& c : colliderComp->GetColliders())
	{
		if (c.expired()) continue;
		auto hit = MV1CollCheck_Line(c.lock()->modelId_, -1, gravHitPosUp_, gravHitPosDown_);

		if (hit.HitFlag == 1 && VDot(dirGravity, jumpPow_) > 0.0f)
		{
			float distSq = VSquareSize(VSub(hit.HitPosition, gravHitPosUp_));
			if (distSq < minDistSq)
			{
				minDistSq = distSq;
				closestHitPos = hit.HitPosition;
				isHit = true;
			}
		}
	}

	if (isHit)
	{
		// 「カプセルの最下端」が床の 1.0f 上に来るように配置する
		// これにより CollisionCapsule 側で床とめり込み判定されなくなり、振動が消える
		movedPos_ = VAdd(closestHitPos, VScale(dirUpGravity, footOffset + 1.0f));
		jumpPow_ = AsoUtility::VECTOR_ZERO;

		if (onLanding_)
		{
			onLanding_();
		}
	}
}