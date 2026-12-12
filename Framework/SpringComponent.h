#pragma once

#include <algorithm>

#include "AnimatorComponent.h"
#include "GameObject.h"
#include "MonoBehavior.h"
#include "ObjectTags.h"
#include "PlayerController.h"
#include "Rigidbody2DComponent.h"

// ばね（1 マス）。プレイヤーが触れると上へ跳ね上げる。
// directionX を ±1 にすると横向きのばねになり、その向きへ弾き飛ばす（プレハブ spring_right / spring_left）。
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

	// 横向きのばねで弾き飛ばす横の速さ（px/秒）。これも全ての横向きのばねで共有する。
	// ダッシュの速さ（300 × 2.3 ≒ 690）より速くして、弾かれたと分かるようにする
	static inline float sideBounceSpeed = 1100.0f;

	// 弾く向き。0 は上向きのばね、+1 は右へ、-1 は左へ。プレハブが決める
	float directionX = 0.f;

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

		if (directionX != 0.f)
		{
			// 横向き：すでにその向きへ十分速く飛んでいるとき（弾いた直後など）は何もしない
			if (rb->GetVelocity().x * directionX > sideBounceSpeed * 0.8f)
			{
				return;
			}

			player->LaunchFromSideSpring(directionX, sideBounceSpeed);
			StartBounceAnim();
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
		StartBounceAnim();
	}

	void StartBounceAnim()
	{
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
