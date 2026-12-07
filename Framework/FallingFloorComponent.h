#pragma once

#include <algorithm>
#include <cmath>

#include "AnimatorComponent.h"
#include "BoxCollider2D.h"
#include "GameObject.h"
#include "MonoBehavior.h"
#include "ObjectTags.h"
#include "Rigidbody2DComponent.h"
#include "Scene.h"
#include "TransformComponent.h"

// 落ちる床。
//
// プレイヤーが乗ると少し待ってから揺れ始め、そのあと落ちていく。
// 地面にぶつかったら壊れて消え、しばらくすると元の場所へ戻る。
//
// 乗っているプレイヤーは、床の落下速度をそのまま渡して連れていく。
// 重力が乗るのを待つと数フレーム浮いて見えるため
class FallingFloorComponent : public MonoBehavior
{
public:
	// 調整値は全ての落ちる床で共有する。
	// 1 つ変えれば、置いてある床がまとめて変わる

	// 乗ってから揺れ始めるまで
	static inline float triggerDelay = 0.5f;

	// 揺れてから落ち始めるまで
	static inline float shakeDuration = 0.5f;

	// 揺れ幅（px）
	static inline float shakeAmount = 3.0f;

	// 落下の加速度
	static inline float fallAcceleration = 1200.0f;

	// 落下速度の上限
	static inline float fallMaxSpeed = 800.0f;

	// 壊れてから元の場所へ戻るまで
	static inline float respawnDelay = 1.5f;

	// 何にも当たらなかったときに、これだけ落ちたら壊れる
	static inline float maxFallDistance = 2000.0f;

	void Awake() override
	{
		if (owner == nullptr)
		{
			return;
		}

		originalPosition = owner->GetTransform()->GetPosition();
	}

	void Update(const float deltaTime) override
	{
		if (owner == nullptr)
		{
			return;
		}

		switch (state)
		{
		case State::Idle:
			UpdateIdle();
			break;

		case State::Waiting:
			UpdateWaiting(deltaTime);
			break;

		case State::Shaking:
			UpdateShaking(deltaTime);
			break;

		case State::Falling:
			UpdateFalling(deltaTime);
			break;

		case State::Broken:
			UpdateBroken(deltaTime);
			break;
		}
	}

private:
	enum class State
	{
		Idle,      // 待機
		Waiting,   // 乗られた。揺れ始めるまでの間
		Shaking,   // 揺れている
		Falling,   // 落ちている
		Broken     // 壊れて消えている
	};

	// この床の上に立っているプレイヤーを返す。いなければ nullptr
	GameObject* FindPlayerOnTop() const
	{
		const auto* selfCollider = owner->GetComponent<BoxCollider2D>();

		if (selfCollider == nullptr)
		{
			return nullptr;
		}

		auto* scene = owner->GetContext().gameScene;

		if (scene == nullptr)
		{
			return nullptr;
		}

		const AABB selfAABB = selfCollider->GetWorldAABB();

		for (const auto& other : scene->GetObjects())
		{
			if (other->GetTag() != ObjectTag::PLAYER)
			{
				continue;
			}

			const auto* playerCollider = other->GetComponent<BoxCollider2D>();

			if (playerCollider == nullptr)
			{
				continue;
			}

			const AABB playerAABB = playerCollider->GetWorldAABB();

			// 横に重なっていて、足元が床の上面の近くにあるか
			const float overlapX =
				(std::min)(selfAABB.max.x, playerAABB.max.x) -
				(std::max)(selfAABB.min.x, playerAABB.min.x);

			if (overlapX <= 0.f)
			{
				continue;
			}

			const float footDistance =
				std::abs(playerAABB.min.y - selfAABB.max.y);

			if (footDistance <= contactMargin)
			{
				return other.get();
			}
		}

		return nullptr;
	}

	// 落ちた先に地面があるか
	bool HasHitGround() const
	{
		const auto* selfCollider = owner->GetComponent<BoxCollider2D>();

		if (selfCollider == nullptr)
		{
			return false;
		}

		auto* scene = owner->GetContext().gameScene;

		if (scene == nullptr)
		{
			return false;
		}

		const AABB selfAABB = selfCollider->GetWorldAABB();

		for (const auto& other : scene->GetObjects())
		{
			if (other.get() == owner)
			{
				continue;
			}

			const ObjectTag tag = other->GetTag();

			if (tag != ObjectTag::GROUND && tag != ObjectTag::BLOCK)
			{
				continue;
			}

			// ほかの落ちる床とは当たらない。重ねて置いたとき連鎖しないように
			if (other->GetComponent<FallingFloorComponent>() != nullptr)
			{
				continue;
			}

			const auto* otherCollider = other->GetComponent<BoxCollider2D>();

			if (otherCollider == nullptr || otherCollider->IsTrigger())
			{
				continue;
			}

			const AABB box = otherCollider->GetWorldAABB();

			if (selfAABB.min.x < box.max.x && selfAABB.max.x > box.min.x &&
				selfAABB.min.y < box.max.y && selfAABB.max.y > box.min.y)
			{
				return true;
			}
		}

		return false;
	}

	void UpdateIdle()
	{
		if (FindPlayerOnTop() != nullptr)
		{
			state = State::Waiting;
			timer = 0.f;
		}
	}

	void UpdateWaiting(const float deltaTime)
	{
		timer += deltaTime;

		if (timer >= triggerDelay)
		{
			state = State::Shaking;
			timer = 0.f;
		}
	}

	void UpdateShaking(const float deltaTime)
	{
		timer += deltaTime;

		// 細かく左右に震わせる。見た目だけなので当たり判定はずらさない
		const float phase = timer * shakeSpeed;
		const float offsetX = std::sin(phase) * shakeAmount;

		DirectX::XMFLOAT3 position = originalPosition;
		position.x += offsetX;
		owner->GetTransform()->SetPosition(position);

		if (timer >= shakeDuration)
		{
			owner->GetTransform()->SetPosition(originalPosition);

			// 乗っているプレイヤーを起こす。
			// 床の上で止まっていると剛体が眠っており、
			// そのままだと操作するまで落ちない
			if (GameObject* rider = FindPlayerOnTop())
			{
				if (auto* riderRb = rider->GetComponent<Rigidbody2DComponent>())
				{
					riderRb->Wake();
				}
			}

			state = State::Falling;
			timer = 0.f;
			fallSpeed = 0.f;
		}
	}

	void UpdateFalling(const float deltaTime)
	{
		// 動かす前に、乗っているプレイヤーを探す
		GameObject* rider = FindPlayerOnTop();

		fallSpeed = (std::min)(
			fallSpeed + fallAcceleration * deltaTime,
			fallMaxSpeed);

		const float moveDown = fallSpeed * deltaTime;

		DirectX::XMFLOAT3 position = owner->GetTransform()->GetPosition();
		position.y -= moveDown;
		owner->GetTransform()->SetPosition(position);

		// 乗っているプレイヤーを同じだけ下へ連れていく。
		//
		// 物理に任せると、重力が乗るまでの数フレームだけ
		// プレイヤーが取り残されて浮いて見えるため、ここで直接動かす。
		// ただし上へ向かっている（ジャンプした）ときは触らない。
		// そうしないと床に縛り付けられてジャンプできなくなる
		if (rider != nullptr)
		{
			auto* riderRb = rider->GetComponent<Rigidbody2DComponent>();

			const bool isJumping =
				riderRb != nullptr && riderRb->GetVelocity().y > jumpEscapeSpeed;

			if (!isJumping && riderRb != nullptr)
			{
				// 速度だけを床に合わせる。
				//
				// Transform も動かすと、この速度で物理が進める分と
				// 合わせて二重に落ち、床をすり抜けてしまう。
				// とくにスライディング中は重力が 0 なので、
				// 物理が押し戻さずにそのまま下へ抜ける
				riderRb->SetVelocity({
					riderRb->GetVelocity().x,
					-fallSpeed
					});

				riderRb->Wake();
			}
		}

		const float fallen = originalPosition.y - position.y;

		if (HasHitGround() || fallen >= maxFallDistance)
		{
			Hide();

			state = State::Broken;
			timer = 0.f;
		}
	}

	void UpdateBroken(const float deltaTime)
	{
		timer += deltaTime;

		if (timer < respawnDelay)
		{
			return;
		}

		// 元の場所へ戻す。
		// プレイヤーが場所にいる間は戻さない（埋まってしまうため）
		owner->GetTransform()->SetPosition(originalPosition);

		if (FindPlayerOnTop() != nullptr)
		{
			return;
		}

		Show();

		state = State::Idle;
		timer = 0.f;
		fallSpeed = 0.f;
	}

	void SetVisible(const bool visible) const
	{
		if (auto* anim = owner->GetComponent<AnimatorComponent>())
		{
			anim->SetEnabled(visible);
		}

		if (auto* collider = owner->GetComponent<BoxCollider2D>())
		{
			collider->SetColliderActive(visible);
		}
	}

	void Hide() const
	{
		SetVisible(false);
	}

	void Show() const
	{
		SetVisible(true);
	}

	// 足元がこれだけ近ければ「乗っている」とみなす
	static constexpr float contactMargin = 6.0f;

	// 揺れの速さ（ラジアン毎秒）
	static constexpr float shakeSpeed = 40.0f;

	// これより上へ速ければ「ジャンプした」とみなし、床から離す
	static constexpr float jumpEscapeSpeed = 1.0f;

	State state = State::Idle;
	float timer = 0.f;
	float fallSpeed = 0.f;

	DirectX::XMFLOAT3 originalPosition = { 0.f, 0.f, 0.f };
};
