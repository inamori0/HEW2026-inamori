#pragma once

#include <algorithm>
#include <cmath>

#include "AnimatorComponent.h"
#include "BoxCollider2D.h"
#include "GameObject.h"
#include "MonoBehavior.h"
#include "ObjectTags.h"
#include "RenderLayer.h"
#include "Rigidbody2DComponent.h"
#include "Scene.h"
#include "SpikeComponent.h"
#include "TransformComponent.h"

// 針の罠ブロック（1 マス、プレハブ spike_trap）。
//
// ふつうの地形として乗れる。上に乗ったプレイヤーが離れる（通り過ぎる）と、
// 少し待ってからブロックの上に針が出てきて、しばらくすると引っ込む。
// 走り抜ければ平気だが、引き返したり止まったりすると刺さる。
//
// 針はふつうの針（tile_spike.png）と同じ絵・同じ当たり判定のオブジェクトを、
// 最初に出すときに作る（シーンの JSON には保存されない）。
// ブロックより奥に描くので、引っ込んでいる間はブロックに隠れて見えない
class SpikeTrapComponent : public MonoBehavior
{
public:
	// 調整値は全ての罠で共有する（落ちる床と同じ考え方）

	// プレイヤーが離れてから、針が出始めるまで（秒）
	static inline float triggerDelay = 0.25f;

	// 針が出きってから、引っ込み始めるまで（秒）
	static inline float stayDuration = 1.5f;

	void Update(const float deltaTime) override
	{
		if (owner == nullptr)
		{
			return;
		}

		const bool isPlayerOnTop = IsPlayerOnTop();

		switch (state)
		{
		case State::Idle:
			// 乗られたら、離れるのを待つ
			if (isPlayerOnTop)
			{
				state = State::Occupied;
			}
			break;

		case State::Occupied:
			if (!isPlayerOnTop)
			{
				state = State::Warning;
				timer = 0.f;
			}
			break;

		case State::Warning:
			// 出る前に先だけ少しのぞかせて、「来る」と分からせる
			timer += deltaTime;
			SetSpikeRise(warningPeek * std::min(1.f, timer / (std::max)(triggerDelay, 0.001f)));

			if (timer >= triggerDelay)
			{
				state = State::Rising;
				timer = 0.f;
			}
			break;

		case State::Rising:
			timer += deltaTime;
			SetSpikeRise(warningPeek + (1.f - warningPeek) * std::min(1.f, timer / riseDuration));

			if (timer >= riseDuration)
			{
				state = State::Out;
				timer = 0.f;
			}
			break;

		case State::Out:
			timer += deltaTime;

			if (timer >= stayDuration)
			{
				state = State::Retracting;
				timer = 0.f;
			}
			break;

		case State::Retracting:
			timer += deltaTime;
			SetSpikeRise(1.f - std::min(1.f, timer / retractDuration));

			if (timer >= retractDuration)
			{
				// 引っ込んだときにまた乗っていれば、離れたところでもう一度出す
				state = isPlayerOnTop ? State::Occupied : State::Idle;
				timer = 0.f;
			}
			break;
		}
	}

	void OnDestroy() override
	{
		// 編集モードで罠を消したときに、出しておいた針だけが残って刺さらないようにする。
		// ここで Destroy は呼ばない。OnDestroy は Scene::FlushPending の途中で呼ばれ、
		// そこで足した「消す予約」はその直後にまとめて捨てられてしまうため。隠して判定を切るだけにする
		if (spike != nullptr)
		{
			SetSpikeRise(0.f);
			spike = nullptr;
		}
	}

private:
	enum class State
	{
		Idle,        // 針は引っ込んでいる。乗られるのを待つ
		Occupied,    // 乗られている。離れるのを待つ
		Warning,     // 離れた。先だけのぞかせて、出るのを待つ
		Rising,      // 出ている途中
		Out,         // 出きっている
		Retracting   // 引っ込んでいる途中
	};

	// 足元がこれだけ近ければ「乗っている」とみなす（落ちる床と同じ）
	static constexpr float contactMargin = 6.0f;

	// 出るのと引っ込むのにかける時間（秒）。出るのは一瞬、引っ込むのは見える速さ
	static constexpr float riseDuration = 0.06f;
	static constexpr float retractDuration = 0.2f;

	// 待っている間にのぞかせる割合（1 マスのうち）。針の先 2 割ほど
	static constexpr float warningPeek = 0.2f;

	// 針の当たり判定を有効にする出具合。半分以上出たら刺さる。
	// のぞかせている間（warningPeek）は刺さらない
	static constexpr float activeRise = 0.5f;

	bool IsPlayerOnTop() const
	{
		const auto* selfCollider = owner->GetComponent<BoxCollider2D>();
		auto* scene = owner->GetContext().gameScene;

		if (selfCollider == nullptr || scene == nullptr)
		{
			return false;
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

			const float overlapX =
				(std::min)(selfAABB.max.x, playerAABB.max.x) -
				(std::max)(selfAABB.min.x, playerAABB.min.x);

			if (overlapX > 0.f &&
				std::abs(playerAABB.min.y - selfAABB.max.y) <= contactMargin)
			{
				return true;
			}
		}

		return false;
	}

	// 針の出具合を決める。0 で完全に引っ込み（ブロックに隠れる）、1 でブロックの上に出きる
	void SetSpikeRise(const float rise)
	{
		GameObject* target = GetOrCreateSpike();

		if (target == nullptr)
		{
			return;
		}

		// 毎回ブロックの位置から決める。編集モードでブロックを動かしても、針がついてくる
		const DirectX::XMFLOAT3 base = owner->GetTransform()->GetPosition();
		const float tileSize = owner->GetTransform()->GetScale().y;

		target->GetTransform()->SetPosition({ base.x, base.y + tileSize * rise, base.z });

		if (auto* anim = target->GetComponent<AnimatorComponent>())
		{
			anim->SetEnabled(rise > 0.f);
		}

		if (auto* collider = target->GetComponent<BoxCollider2D>())
		{
			collider->SetColliderActive(rise >= activeRise);
		}
	}

	GameObject* GetOrCreateSpike()
	{
		if (spike != nullptr)
		{
			return spike;
		}

		auto* scene = owner->GetContext().gameScene;

		if (scene == nullptr)
		{
			return nullptr;
		}

		spike = scene->Add2DObject();

		if (spike == nullptr)
		{
			return nullptr;
		}

		spike->SetName("SpikeTrapSpike");
		spike->SetTag(ObjectTag::SPIKE);

		// ブロック（並び順 0）より奥に描く。引っ込んでいる間はブロックの後ろに隠れる
		auto& anim = spike->AddComponent<AnimatorComponent>(spike->GetRenderer());
		anim.SetRenderLayer(RenderLayer::Default);
		anim.SetSortOrder(-1);
		anim.SetStatic(L"../../assets/tile_spike.png");

		spike->GetTransform()->SetScale(owner->GetTransform()->GetScale());

		auto& rb = spike->AddComponent<Rigidbody2DComponent>(*spike->GetTransform(), 1.0f);
		rb.SetGravity(0.0f);
		rb.SetIsStatic(true);

		// ふつうの針（PrefabRegistry の spike）と同じ当たり判定。絵とぴったり同じ大きさ
		spike->AddComponent<BoxCollider2D>(
			DirectX::XMFLOAT2(0.5f, 21.0f / 64.0f),
			DirectX::XMFLOAT2(0.0f, -11.0f / 64.0f),
			true,
			*spike->GetTransform());

		spike->AddComponent<SpikeComponent>().SetDirection(SpikeComponent::Direction::Up);

		return spike;
	}

	State state = State::Idle;
	float timer = 0.f;
	GameObject* spike = nullptr;
};
