#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "AnimatorComponent.h"
#include "GameObject.h"
#include "MonoBehavior.h"
#include "PlayerController.h"
#include "RenderLayer.h"
#include "Scene.h"
#include "SpeedBoostComponent.h"

// ダッシュ中に残像を置くコンポーネント。
// あらかじめ作った残像用オブジェクトを使い回すので、毎回の生成は起きない。
// 加速しているときは虹色の残像を使う。
class AfterImageComponent : public MonoBehavior
{
public:
	// 残像を置く間隔（秒）
	float interval = 0.05f;

	// 残像が消えるまでの時間（秒）
	float life = 0.22f;

	// 加速の段階が 1 つ上がるごとに、残像を置く細かさ（1 秒あたりの数）を何倍ずつ増やすか。
	// 0.8 なら 1 段階で 1.8 倍、3 段階で 3.4 倍。加速するほど残像が詰まって濃く見える
	float densityPerStack = 0.8f;

	// 加速の段階が 1 つ上がるごとに、残像が残る時間を何倍ずつ延ばすか。
	// 0.35 なら 1 段階で 1.35 倍。加速するほど残像の列が長くなる
	float lifePerStack = 0.35f;

	void Start() override
	{
		player = owner->GetComponent<PlayerController>();
		speedBoost = owner->GetComponent<SpeedBoostComponent>();

		Scene* scene = owner->GetContext().gameScene;

		if (scene == nullptr)
		{
			return;
		}

		// 用意する残像の数は、今の数字で同時に出る最大の数から決める。
		// 決まった数（以前は 6 体）だと、残る時間を延ばしたり間かくを細かくしたりしたときに足りず、
		// 古い残像が途中で引きはがされて列が短く見える。
		// 遊んでいる途中では増やさない（シーンの物の一覧を回している最中に足すと壊れるため）。
		// 編集モードで数字を変えたあと遊ぶモードに入ればシーンが作り直されるので、そこで数が合う
		const int maxStack = speedBoost != nullptr ? (std::max)(speedBoost->maxStackCount, 0) : 0;
		const float lifeAtMax = life * (1.f + static_cast<float>(maxStack) * lifePerStack);
		const float intervalAtMax = interval / (1.f + static_cast<float>(maxStack) * densityPerStack);

		// 水色は加速していないときだけ（段階 0）。紫のドリフトは加速中にも出るので、いちばん詰まるときに合わせる
		const int normalGhostCount = GhostCountFor(life, interval);
		const int driftGhostCount = GhostCountFor(lifeAtMax, intervalAtMax);

		// 虹色は 6 色を順に使うので、1 色あたりは 6 回に 1 回しか置かれない
		const int rainbowGhostPerColor =
			GhostCountFor(lifeAtMax, intervalAtMax * static_cast<float>(rainbowColorCount));

		// 通常のダッシュの残像は水色。
		// ダッシュのオーブ（tools/gen_dash_orb.py）と同じ水色で、「ダッシュの力」の色をそろえる。
		// 加速しているときは、これと見分けがつくよう虹色にする（下）
		for (int i = 0; i < normalGhostCount; ++i)
		{
			CreateGhost(
				*scene,
				L"../../assets/look2/player/dango_ghost_c.png",
				-1);
		}

		// ドリフト（切り返しの慣性で滑っている間）の残像は紫。
		// 水色のふつうのダッシュ・虹色の加速と見分けて、「今は滑っている」と分かるようにする。
		// 絵は虹色の紫（_p）と同じものを使い、ドリフト専用の枠（driftColorIndex）として別に持つ
		for (int i = 0; i < driftGhostCount; ++i)
		{
			CreateGhost(
				*scene,
				L"../../assets/look2/player/dango_ghost_p.png",
				driftColorIndex);
		}

		// 虹色の残像。色ごとに rainbowGhostPerColor 体ずつ用意する
		const wchar_t* rainbowPaths[rainbowColorCount] =
		{
			L"../../assets/look2/player/dango_ghost_r.png",
			L"../../assets/look2/player/dango_ghost_o.png",
			L"../../assets/look2/player/dango_ghost_y.png",
			L"../../assets/look2/player/dango_ghost_g.png",
			L"../../assets/look2/player/dango_ghost_b.png",
			L"../../assets/look2/player/dango_ghost_p.png"
		};

		for (int repeat = 0; repeat < rainbowGhostPerColor; ++repeat)
		{
			for (int color = 0; color < rainbowColorCount; ++color)
			{
				CreateGhost(*scene, rainbowPaths[color], color);
			}
		}
	}

	void Update(float deltaTime) override
	{
		if (ghosts.empty())
		{
			return;
		}

		// 寿命が切れた残像を消す
		for (Ghost& ghost : ghosts)
		{
			if (ghost.timer <= 0.f)
			{
				continue;
			}

			ghost.timer -= deltaTime;

			if (ghost.timer <= 0.f)
			{
				SetGhostVisible(ghost, false);
			}
		}

		const bool isDashing = player != nullptr && player->IsDashing();

		if (!isDashing)
		{
			spawnTimer = 0.f;
			return;
		}

		spawnTimer -= deltaTime;

		if (spawnTimer > 0.f)
		{
			return;
		}

		// 加速の段階が上がるほど、残像を細かく置いて濃く見せる
		const int stack = player != nullptr ? player->GetBoostStack() : 0;

		const float density = 1.f + static_cast<float>(stack) * densityPerStack;

		// 0 にすると毎フレーム置き続けて止まらなくなるので、間かくには下限を付ける
		spawnTimer = (std::max)(interval, minInterval) / density;

		Spawn(1.f + static_cast<float>(stack) * lifePerStack, stack >= 1, player != nullptr && player->IsDrifting());
	}

private:
	struct Ghost
	{
		GameObject* object = nullptr;
		float timer = 0.f;

		// -1 なら通常色、0 以上なら虹色の何番目か
		int colorIndex = -1;
	};

	// 間かくの下限（秒）。60fps の 1 フレームより短くしても、1 フレームに 1 つしか置かれない
	static constexpr float minInterval = 1.f / 60.f;

	// 用意する残像の数の上限。数字を極端にしたときに、物を何百も作らないようにする
	static constexpr int maxGhostCountPerColor = 64;

	// 間かく interval ごとに置き、life で消えるとき、同時に見えている最大の数（＋入れ替わりの 1 体）
	static int GhostCountFor(const float ghostLife, const float spawnInterval)
	{
		const float safeInterval = (std::max)(spawnInterval, minInterval / 16.f);
		const int count = static_cast<int>(std::ceil((std::max)(ghostLife, 0.f) / safeInterval)) + 1;
		return std::clamp(count, 1, maxGhostCountPerColor);
	}
	static constexpr int rainbowColorCount = 6;

	// ドリフトの紫の残像の枠を表す番号。虹色の番号（0〜5）・水色（-1）と重ならない値
	static constexpr int driftColorIndex = 100;

	void CreateGhost(Scene& scene, const wchar_t* path, int colorIndex)
	{
		GameObject* ghost = scene.Add2DObject();

		if (ghost == nullptr)
		{
			return;
		}

		ghost->SetName("PlayerAfterImage");

		AnimatorComponent& ghostAnim =
			ghost->AddComponent<AnimatorComponent>(ghost->GetRenderer());

		ghostAnim.SetRenderLayer(RenderLayer::Default);
		ghostAnim.SetSortOrder(9);
		ghostAnim.SetStatic(path);
		ghostAnim.SetEnabled(false);

		// SetStatic が画像の大きさでスケールを上書きするので、後から合わせる
		ghost->GetTransform()->SetScale(owner->GetTransform()->GetScale());

		ghosts.push_back({ ghost, 0.f, colorIndex });
	}

	void SetGhostVisible(Ghost& ghost, bool visible) const
	{
		if (ghost.object == nullptr)
		{
			return;
		}

		if (AnimatorComponent* ghostAnim =
			ghost.object->GetComponent<AnimatorComponent>())
		{
			ghostAnim->SetEnabled(visible);
		}
	}

	void Spawn(float lifeScale, bool useRainbow, bool isDrifting)
	{
		// ドリフト中は加速中でも紫にする（滑っていることを優先して見せる）。
		// 虹色のときは色を順番に送る
		const int wantedColor =
			isDrifting ? driftColorIndex :
			useRainbow ? nextColor % rainbowColorCount : -1;

		if (useRainbow && !isDrifting)
		{
			nextColor = (nextColor + 1) % rainbowColorCount;
		}

		// 使いたい色の中から、消えているものを探す
		Ghost* target = nullptr;

		for (Ghost& ghost : ghosts)
		{
			if (ghost.colorIndex != wantedColor)
			{
				continue;
			}

			if (ghost.timer <= 0.f)
			{
				target = &ghost;
				break;
			}

			// 空きが無ければ、いちばん古いものを使う
			if (target == nullptr || ghost.timer < target->timer)
			{
				target = &ghost;
			}
		}

		if (target == nullptr || target->object == nullptr)
		{
			return;
		}

		target->object->GetTransform()->SetPosition(
			owner->GetTransform()->GetPosition());

		target->object->GetTransform()->SetScale(
			owner->GetTransform()->GetScale());

		if (AnimatorComponent* ghostAnim =
			target->object->GetComponent<AnimatorComponent>())
		{
			ghostAnim->SetFlipX(player != nullptr && !player->IsFacingRight());
			ghostAnim->SetEnabled(true);
		}

		target->timer = life * lifeScale;
	}

	PlayerController* player = nullptr;
	std::vector<Ghost> ghosts;
	SpeedBoostComponent* speedBoost = nullptr;

	float spawnTimer = 0.f;
	int nextColor = 0;
};
