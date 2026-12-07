#pragma once

#include <cmath>

#include "AnimatorComponent.h"
#include "BreakEffectComponent.h"
#include "GameObject.h"
#include "MonoBehavior.h"
#include "RenderLayer.h"
#include "Scene.h"
#include "TransformComponent.h"

// 起動しているチェックポイントから出すエフェクト。
//
// ・起動した瞬間に、光の輪が一度だけ広がり、粒が八方へ散る
// ・起動している間は、旗のまわりから光の粒が立ちのぼり続ける
//
// 粒そのものの動きは BreakEffectComponent に任せている。
// あちらは「速度・重力・寿命・大きさの変化」を持っているので、
// 重力を負の値にすると、そのまま立ちのぼる粒になる
class CheckpointEffectComponent : public MonoBehavior
{
public:
	// 調整値
	static inline float burstRingSize = 40.f;     // 輪の始まりの大きさ
	static inline float burstRingGrow = 220.f;    // 輪の終わりの大きさ
	static inline float burstRingLife = 0.35f;
	static inline int   burstSparkCount = 10;     // 起動した瞬間に散る粒の数
	static inline float burstSparkSpeed = 320.f;

	static inline float sparkInterval = 0.10f;    // 立ちのぼる粒を出す間隔（秒）
	static inline float sparkRiseSpeed = 90.f;    // 立ちのぼる速さ
	static inline float sparkLife = 0.9f;
	static inline float sparkSpread = 22.f;       // 左右へのばらつき

	void SetActive(const bool value)
	{
		if (isActive == value)
		{
			return;
		}

		isActive = value;

		if (isActive)
		{
			Burst();
			timer = 0.f;
		}
	}

	void Update(float deltaTime) override
	{
		MonoBehavior::Update(deltaTime);

		if (!isActive || owner == nullptr)
		{
			return;
		}

		timer += deltaTime;

		if (timer < sparkInterval)
		{
			return;
		}

		timer -= sparkInterval;

		SpawnRisingSpark();
	}

private:
	GameObject* Spawn(
		const wchar_t* texturePath,
		const DirectX::XMFLOAT3& position,
		const float size,
		const int sortOrder) const
	{
		if (owner == nullptr)
		{
			return nullptr;
		}

		Scene* scene = owner->GetContext().gameScene;

		if (scene == nullptr)
		{
			return nullptr;
		}

		GameObject* object = scene->Add2DObject();

		if (object == nullptr)
		{
			return nullptr;
		}

		object->SetName("CheckpointEffect");

		AnimatorComponent& anim =
			object->AddComponent<AnimatorComponent>(object->GetRenderer());

		anim.SetRenderLayer(RenderLayer::Default);
		anim.SetSortOrder(sortOrder);
		anim.SetStatic(texturePath);

		object->GetTransform()->SetScale({ size, size, 1.f });
		object->GetTransform()->SetPosition(position);

		return object;
	}

	// 起動した瞬間の一発
	void Burst() const
	{
		const DirectX::XMFLOAT3 center =
			owner->GetTransform()->GetPosition();

		if (GameObject* ring =
			Spawn(L"../../assets/fx_ring.png", center, burstRingSize, 11))
		{
			BreakEffectComponent& fx =
				ring->AddComponent<BreakEffectComponent>();

			fx.velocity = { 0.f, 0.f };
			fx.SetScaleRange(burstRingSize, burstRingGrow);
			fx.life = burstRingLife;
			fx.pieceGravity = 0.f;
		}

		for (int i = 0; i < burstSparkCount; ++i)
		{
			const float angle =
				6.2831853f * static_cast<float>(i) /
				static_cast<float>(burstSparkCount);

			GameObject* spark =
				Spawn(L"../../assets/fx_spark.png", center, 22.f, 10);

			if (spark == nullptr)
			{
				continue;
			}

			BreakEffectComponent& fx =
				spark->AddComponent<BreakEffectComponent>();

			fx.velocity =
			{
				std::cos(angle) * burstSparkSpeed,
				std::sin(angle) * burstSparkSpeed + 80.f
			};

			fx.SetScaleRange(22.f, 0.f);
			fx.life = 0.4f;
			fx.pieceGravity = 300.f;
		}
	}

	// 起動している間、立ちのぼり続ける粒
	void SpawnRisingSpark()
	{
		const DirectX::XMFLOAT3 center =
			owner->GetTransform()->GetPosition();

		++sparkIndex;

		const float t = static_cast<float>(sparkIndex);

		// 黄金角で回すと、同じ場所に続けて出にくい
		const float offsetX = std::sin(t * 2.399963f) * sparkSpread;
		const float offsetY = -26.f + std::sin(t * 1.7f) * 6.f;

		GameObject* spark = Spawn(
			L"../../assets/fx_spark.png",
			{ center.x + offsetX, center.y + offsetY, center.z },
			18.f,
			9);

		if (spark == nullptr)
		{
			return;
		}

		BreakEffectComponent& fx =
			spark->AddComponent<BreakEffectComponent>();

		fx.velocity = { std::sin(t * 0.9f) * 12.f, sparkRiseSpeed };
		fx.SetScaleRange(18.f, 0.f);
		fx.life = sparkLife;

		// 負の重力。落ちずに、ゆっくり加速しながら上がっていく
		fx.pieceGravity = -40.f;
	}

	bool isActive = false;
	float timer = 0.f;
	int sparkIndex = 0;
};
