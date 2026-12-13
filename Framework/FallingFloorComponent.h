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

// 消える床（プレハブ名は以前のまま falling_floor）。
//
// プレイヤーが乗ると少し待ってから揺れ始め、そのあとその場で消える。
// しばらくすると元の場所に戻る。
//
// 以前は揺れたあと下へ落ちていき、地面にぶつかって消えていたが、
// 「落ちる」のではなく「消える」床にした。
//
// isOneWay を入れると、すり抜け床と同じく下から通り抜けられる（床ごとに選ぶ）
class FallingFloorComponent : public MonoBehavior
{
public:
	// 調整値は全ての落ちる床で共有する。
	// 1 つ変えれば、置いてある床がまとめて変わる

	// 乗ってから揺れ始めるまで
	static inline float triggerDelay = 0.5f;

	// 揺れてから消えるまで
	static inline float shakeDuration = 0.5f;

	// 揺れ幅（px）
	static inline float shakeAmount = 3.0f;

	// 消えてから元の場所へ戻るまで
	static inline float respawnDelay = 1.5f;

	// すり抜け床と同じく、下から通り抜けられるか。これだけは床ごとに選ぶ（シーンに保存）
	bool isOneWay = false;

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

		// すり抜けるかどうかはタグで決まる（プレイヤーも物理も ONE_WAY_PLATFORM を見ている）。
		// インスペクターでいつ切り替えてもすぐ効くよう、毎フレーム合わせる
		const ObjectTag wantedTag = isOneWay ? ObjectTag::ONE_WAY_PLATFORM : ObjectTag::GROUND;

		if (owner->GetTag() != wantedTag)
		{
			owner->SetTag(wantedTag);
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
		Broken     // 消えている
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
			// その場で消える。乗っているプレイヤーは足場が無くなるので、そのまま落ちる
			owner->GetTransform()->SetPosition(originalPosition);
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

	State state = State::Idle;
	float timer = 0.f;

	DirectX::XMFLOAT3 originalPosition = { 0.f, 0.f, 0.f };
};
