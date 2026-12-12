#pragma once

#include <algorithm>

#include "AnimatorComponent.h"
#include "GameObject.h"
#include "MonoBehavior.h"
#include "ObjectTags.h"
#include "PlayerController.h"
#include "Rigidbody2DComponent.h"

// ばね（1 マス）。プレイヤーが触れると上へ跳ね上げる。
//
// 上から踏んだときだけでなく、横から触れても跳ねる。
// 見た目２のダンゴムシはジャンプできないので、上からしか効かないと
// 地面に置いたばねに乗る手段がない。
//
// 当たり判定はトリガー（すり抜ける）。地形として受け止めると、
// 着地した瞬間に速度が 0 にされてから跳ね上げることになり、1 フレーム止まって見える
class SpringComponent : public MonoBehavior
{
public:
	// 跳ね上げる高さ（px）。全てのばねで共有する（落ちる床と同じ考え方）。
	// 4 マス：ジャンプ（最大 200px 前後）では届かない高さへ行けるようにする
	static inline float bounceHeight = 256.0f;

	// 跳ねたときの絵（伸びきり → 戻りかけ）を出している時間。
	// PrefabRegistry.cpp の Bounce（2 コマ / 15fps）と同じ長さ
	static constexpr float bounceAnimDuration = 2.0f / 15.0f;

	// 1 回跳ねてから次に跳ねられるまで。
	// 触れている間は毎フレーム呼ばれるので、無いと上がり始めの数フレームで何度も跳ねる
	static constexpr float cooldown = 0.15f;

	void Awake() override
	{
		if (owner != nullptr)
		{
			anim = owner->GetComponent<AnimatorComponent>();
		}

		if (anim != nullptr)
		{
			anim->SetCurrAnimation("Idle");
		}
	}

	void Update(const float deltaTime) override
	{
		cooldownTimer = (std::max)(0.f, cooldownTimer - deltaTime);

		if (bounceAnimTimer > 0.f)
		{
			bounceAnimTimer -= deltaTime;

			if (bounceAnimTimer <= 0.f && anim != nullptr)
			{
				anim->SetCurrAnimation("Idle");
			}
		}
	}

	void OnCollisionEnter2D(const GameObject& other) override
	{
		TryBounce(other);
	}

	// 触れたまま落ちてきた・止まっていたときも跳ねる
	void OnCollisionStay2D(const GameObject& other) override
	{
		TryBounce(other);
	}

private:
	void TryBounce(const GameObject& other)
	{
		if (other.GetTag() != ObjectTag::PLAYER || cooldownTimer > 0.f)
		{
			return;
		}

		auto* player = const_cast<PlayerController*>(other.GetComponent<PlayerController>());
		const auto* rb = other.GetComponent<Rigidbody2DComponent>();

		if (player == nullptr || rb == nullptr)
		{
			return;
		}

		// すでに上へ動いているとき（跳ね上げた直後など）は何もしない。
		// 少しの上向き速度（坂や段差の持ち上げ）では止めないよう、ゆとりを持たせる
		constexpr float risingSpeed = 50.0f;

		if (rb->GetVelocity().y > risingSpeed)
		{
			return;
		}

		player->BounceFromSpring(bounceHeight, owner);

		cooldownTimer = cooldown;
		bounceAnimTimer = bounceAnimDuration;

		if (anim != nullptr)
		{
			anim->SetCurrAnimation("Bounce");
		}
	}

	AnimatorComponent* anim = nullptr;
	float cooldownTimer = 0.f;
	float bounceAnimTimer = 0.f;
};
