#pragma once

#include <algorithm>
#include <string>
#include <vector>

#include "AnimatorComponent.h"
#include "GameObject.h"
#include "MonoBehavior.h"
#include "ObjectTags.h"
#include "RenderLayer.h"
#include "Scene.h"
#include "TextRenderer.h"

// チュートリアルの看板（1 マス）。プレイヤーが触れると、上に「このボタンを押してみて」の板を出す。
//
// 板の 1 行は「キーの形（中にキーの名前）・点か棒・説明」。
// 点は「押す」、棒は「押し続ける」。行は 1〜3 つで、中身は編集モードのインスペクターで書き換える
//（シーンの JSON に保存。SceneLayout の tutorialSettings）。
//
// 絵は tools/gen_tutorial.py。板・キー・点・棒は、看板とは別のオブジェクトとして
// プレイを始めたとき（最初の Update）に作る。編集モードでは出さない
//（ゲームが止まっていて Update が来ないので、作られない）。
class TutorialSignComponent : public MonoBehavior
{
public:
	struct Row
	{
		std::string key = "Z";
		bool hold = false;
		std::string label = "ダッシュ";
	};

	static constexpr int maxRows = 3;

	// 初めて置いたときの中身。ダッシュの説明（Z を押し続ける）
	std::vector<Row> rows = { Row{ "Z", true, "ダッシュ" } };

	// 離れてから板を消すまでの時間（秒）。
	// 触れている間だけだと、看板の前を走り抜けたときに一瞬で消えて読めない
	static constexpr float lingerDuration = 1.0f;

	// 板が下からせり上がって出てくる時間（秒）と距離（px）
	static constexpr float popDuration = 0.12f;
	static constexpr float popDistance = 12.0f;

	void Awake() override
	{
		if (owner != nullptr)
		{
			anim = owner->GetComponent<AnimatorComponent>();
		}
	}

	void Update(const float deltaTime) override
	{
		if (owner == nullptr)
		{
			return;
		}

		if (!hasPopup)
		{
			CreatePopup();
		}

		showTimer = (std::max)(0.f, showTimer - deltaTime);
		const bool isShown = showTimer > 0.f;

		popTimer = isShown ? (std::min)(popDuration, popTimer + deltaTime) : 0.f;

		if (anim != nullptr)
		{
			anim->SetCurrAnimation(isShown ? "On" : "Off");
		}

		for (const Part& part : parts)
		{
			if (part.anim != nullptr)
			{
				part.anim->SetEnabled(isShown);
			}
		}

		if (isShown)
		{
			PlaceParts();
		}
	}

	void OnCollisionEnter2D(const GameObject& other) override
	{
		Touch(other);
	}

	void OnCollisionStay2D(const GameObject& other) override
	{
		Touch(other);
	}

	// 板の上の文字（キーの名前と説明）。GameScene::OnDrawUI から毎フレーム呼ぶ
	void DrawText(TextRenderer& text) const
	{
		if (showTimer <= 0.f || !hasPopup)
		{
			return;
		}

		// 板の線と同じ暗い色（tools/pixel.py の BLACK）
		constexpr DirectX::XMFLOAT4 ink = { 6.f / 255.f, 28.f / 255.f, 27.f / 255.f, 1.f };

		// フォントは 18px。そのままの大きさで、1 行（40px）の中に収まる
		constexpr float fontHeight = 18.f;

		const DirectX::XMFLOAT2 topLeft = PanelTopLeft();

		for (int i = 0; i < RowCount(); ++i)
		{
			const Row& row = rows[i];
			const float rowTop = topLeft.y - RowTopPx(i);

			// キーの名前：キーの形の真ん中
			text.DrawWorld(
				row.key,
				{ topLeft.x + keyLeftPx + keyWidthPx * 0.5f, rowTop - (keyHeightPx - fontHeight) * 0.5f },
				ink, 1.f, TextAlign::Center);

			// 説明：点・棒の右から
			text.DrawWorld(
				row.label,
				{ topLeft.x + labelLeftPx, rowTop - (keyHeightPx - fontHeight) * 0.5f },
				ink, 1.f, TextAlign::Left);
		}
	}

private:
	// ---- 板の中の並び（px）。gen_tutorial.py のドット数 × 2（書き出しの倍率）
	static constexpr float panelWidthPx = 224.f;   // 112 ドット
	static constexpr float padTopPx = 16.f;        // 8 ドット
	static constexpr float rowHeightPx = 40.f;     // 20 ドット
	static constexpr float padBottomPx = 8.f;      // 4 ドット
	static constexpr float keyLeftPx = 16.f;       // キーの左：8 ドット
	static constexpr float keyWidthPx = 48.f;      // キー：24 × 12 ドット
	static constexpr float keyHeightPx = 24.f;
	static constexpr float markLeftPx = 72.f;      // 点・棒の左：36 ドット
	static constexpr float markTopPx = 8.f;        // 行の上から 4 ドット
	static constexpr float labelLeftPx = 112.f;    // 説明の左：56 ドット

	// 看板の上端から板の下端までのすき間（px）
	static constexpr float gapAboveSign = 16.f;

	struct Part
	{
		GameObject* object = nullptr;
		AnimatorComponent* anim = nullptr;

		// 板の左上からの位置（px、下向きが +）と大きさ
		DirectX::XMFLOAT2 offset = {};
		DirectX::XMFLOAT2 size = {};
	};

	int RowCount() const
	{
		return std::clamp(static_cast<int>(rows.size()), 0, maxRows);
	}

	float PanelHeightPx() const
	{
		return padTopPx + rowHeightPx * static_cast<float>((std::max)(1, RowCount())) + padBottomPx;
	}

	static float RowTopPx(const int i)
	{
		return padTopPx + rowHeightPx * static_cast<float>(i);
	}

	DirectX::XMFLOAT2 PanelTopLeft() const
	{
		const DirectX::XMFLOAT3 pos = owner->GetTransform()->GetPosition();
		const float signTop = pos.y + std::abs(owner->GetTransform()->GetScale().y) * 0.5f;

		// せり上がり：出し始めは少し下から
		const float t = popDuration > 0.f ? popTimer / popDuration : 1.f;
		const float rise = (1.f - t) * popDistance;

		return { pos.x - panelWidthPx * 0.5f, signTop + gapAboveSign + PanelHeightPx() - rise };
	}

	void Touch(const GameObject& other)
	{
		if (other.GetTag() == ObjectTag::PLAYER)
		{
			showTimer = lingerDuration;
		}
	}

	void AddPart(Scene& scene, const wchar_t* path, const DirectX::XMFLOAT2 offset, const DirectX::XMFLOAT2 size, const int sortOrder)
	{
		GameObject* object = scene.Add2DObject();

		if (object == nullptr)
		{
			return;
		}

		object->SetName("TutorialPopup");

		AnimatorComponent& partAnim = object->AddComponent<AnimatorComponent>(object->GetRenderer());
		partAnim.SetRenderLayer(RenderLayer::Default);

		// プレイヤーより手前に出す
		partAnim.SetSortOrder(sortOrder);
		partAnim.SetStatic(path);
		partAnim.SetEnabled(false);

		// SetStatic が画像の大きさでスケールを入れるが、念のため絵の大きさにそろえる
		object->GetTransform()->SetScale({ size.x, size.y, 1.f });

		parts.push_back({ object, &partAnim, offset, size });
	}

	void CreatePopup()
	{
		hasPopup = true;

		Scene* scene = owner->GetContext().gameScene;

		if (scene == nullptr)
		{
			return;
		}

		const int rowCount = (std::max)(1, RowCount());
		const wchar_t* panelPaths[maxRows] =
		{
			L"../../assets/ui_tutorial_panel_1.png",
			L"../../assets/ui_tutorial_panel_2.png",
			L"../../assets/ui_tutorial_panel_3.png"
		};

		AddPart(*scene, panelPaths[rowCount - 1], { 0.f, 0.f }, { panelWidthPx, PanelHeightPx() }, 20);

		for (int i = 0; i < RowCount(); ++i)
		{
			const float rowTop = RowTopPx(i);

			AddPart(*scene, L"../../assets/ui_keycap.png",
				{ keyLeftPx, rowTop }, { keyWidthPx, keyHeightPx }, 21);

			if (rows[i].hold)
			{
				AddPart(*scene, L"../../assets/ui_mark_hold.png",
					{ markLeftPx, rowTop + markTopPx }, { 32.f, 8.f }, 21);
			}
			else
			{
				AddPart(*scene, L"../../assets/ui_mark_tap.png",
					{ markLeftPx, rowTop + markTopPx }, { 8.f, 8.f }, 21);
			}
		}
	}

	void PlaceParts()
	{
		const DirectX::XMFLOAT2 topLeft = PanelTopLeft();

		for (const Part& part : parts)
		{
			if (part.object == nullptr)
			{
				continue;
			}

			// offset は左上の角の位置なので、真ん中へ直す（ワールドは上が +y）
			part.object->GetTransform()->SetPosition({
				topLeft.x + part.offset.x + part.size.x * 0.5f,
				topLeft.y - part.offset.y - part.size.y * 0.5f,
				0.f });
		}
	}

	AnimatorComponent* anim = nullptr;
	std::vector<Part> parts;
	bool hasPopup = false;
	float showTimer = 0.f;
	float popTimer = 0.f;
};
