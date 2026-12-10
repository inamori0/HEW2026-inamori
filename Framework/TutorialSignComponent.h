#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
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
// 板の 1 行は「キー（いくつでも）・点か棒・説明」。点は「押す」、棒は「押し続ける」。
// キーは「/」で区切ると別々のキーになり、間に「つなぎ」（初めは or）が入る。
//   例：キー「S/↓」→ [S] or [↓]
// 行は 1〜3 つで、中身は編集モードのインスペクターで書き換える
//（シーンの JSON に保存。SceneLayout の tutorialSettings）。
//
// 板とキーは、書いた文字の長さに合わせて幅を変える。
// そのため絵は 9 つ（板）・3 つ（キー）に切ってあり、辺と真ん中だけを伸ばす（tools/gen_tutorial.py）。
// 文字の幅はフォントで測るしかないので、並べ方は DrawUI（文字を書くところ）で決め、
// 板の絵は次の Update で作る。板が出るのは触れてからなので、1 フレーム遅れても見えない。
class TutorialSignComponent : public MonoBehavior
{
public:
	enum class Mark
	{
		Tap,   // 点：押す
		Hold,  // 棒：押し続ける
		None,  // なし
	};

	struct Row
	{
		std::string keys = "Z";
		std::string joiner = "or";
		Mark mark = Mark::Tap;
		std::string label;
	};

	static constexpr int maxRows = 3;

	// 初めて置いたときの中身。ダッシュの説明（Z を押し続ける）
	std::vector<Row> rows = { Row{ "Z", "or", Mark::Hold, "ダッシュ" } };

	// 離れてから板を消すまでの時間（秒）。
	// 触れている間だけだと、看板の前を走り抜けたときに一瞬で消えて読めない
	static constexpr float lingerDuration = 1.0f;

	// 板が下からせり上がって出てくる時間（秒）と距離（px）
	static constexpr float popDuration = 0.12f;
	static constexpr float popDistance = 12.0f;

	// 今あるすべての看板。GameScene::OnDrawUI が文字を書くのに使う。
	// 全オブジェクト（2500 個ほど）から毎フレーム GetComponent で探すと、それだけで 1ms 以上かかっていた
	static std::vector<TutorialSignComponent*>& All()
	{
		static std::vector<TutorialSignComponent*> all;
		return all;
	}

	TutorialSignComponent()
	{
		All().push_back(this);
	}

	~TutorialSignComponent() override
	{
		std::erase(All(), this);
	}

	TutorialSignComponent(const TutorialSignComponent&) = delete;
	TutorialSignComponent& operator=(const TutorialSignComponent&) = delete;

	void Awake() override
	{
		if (owner != nullptr)
		{
			anim = owner->GetComponent<AnimatorComponent>();
		}
	}

	// 左右の反転（ケーブルを右に出すか左に出すか）。
	// 編集モードでも見た目に出したいので、Update ではなくここで絵に反映する
	bool IsFlipX() const
	{
		return flipX;
	}

	void SetFlipX(const bool inFlip)
	{
		flipX = inFlip;

		if (anim != nullptr)
		{
			anim->SetFlipX(flipX);
		}
	}

	void Update(const float deltaTime) override
	{
		if (owner == nullptr)
		{
			return;
		}

		if (!hasPopup && isLayoutReady)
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

	// 板の上の文字（キーの名前・つなぎ・説明）。GameScene::OnDrawUI から毎フレーム呼ぶ。
	// 初めて呼ばれたときに、文字の幅を測って板の並びを決める
	void DrawUI(TextRenderer& text)
	{
		if (!isLayoutReady)
		{
			BuildLayout(text);
		}

		if (showTimer <= 0.f || !hasPopup || owner == nullptr)
		{
			return;
		}

		// 板の線と同じ暗い色（tools/pixel.py の BLACK）
		constexpr DirectX::XMFLOAT4 ink = { 6.f / 255.f, 28.f / 255.f, 27.f / 255.f, 1.f };

		const DirectX::XMFLOAT2 topLeft = PanelTopLeft();

		for (const TextItem& item : texts)
		{
			text.DrawWorld(
				item.text,
				{ topLeft.x + item.x, topLeft.y - item.y },
				ink, 1.f, item.align);
		}
	}

private:
	// ---- 板の中の並び（px）。gen_tutorial.py のドット数 × 2（書き出しの倍率）
	static constexpr float padSidePx = 16.f;       // 左右の余白：8 ドット
	static constexpr float padTopPx = 16.f;        // 8 ドット
	static constexpr float rowHeightPx = 40.f;     // 20 ドット
	static constexpr float padBottomPx = 8.f;      // 4 ドット
	static constexpr float panelCornerPx = 8.f;    // 板の角：4 ドット
	static constexpr float minPanelWidthPx = 96.f; // 短い 1 行でも板が細くなりすぎないように

	static constexpr float keyHeightPx = 24.f;     // キー：高さ 12 ドット
	static constexpr float keyMinWidthPx = 48.f;   // 1 文字のキーは 24 ドット（前の 1 枚絵と同じ）
	static constexpr float keyPadPx = 12.f;        // 文字の左右に空ける幅
	static constexpr float keyEdgePx = 4.f;        // キーの左右の端：2 ドット
	static constexpr float markTopPx = 8.f;        // 点・棒：行の上から 4 ドット
	static constexpr float gapSmallPx = 8.f;       // キーとつなぎ、キーと点・棒の間
	static constexpr float gapLabelPx = 16.f;      // 説明の前

	// フォントは 18px。キーの高さ（24px）の真ん中に置くため、上から 3px 下げる
	static constexpr float fontHeightPx = 18.f;
	static constexpr float textTopPx = (keyHeightPx - fontHeightPx) * 0.5f;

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

	struct PieceRect
	{
		const wchar_t* path = nullptr;
		float x = 0.f;
		float y = 0.f;
		float w = 0.f;
		float h = 0.f;
		int sortOrder = 0;
	};

	struct TextItem
	{
		std::string text;
		float x = 0.f;
		float y = 0.f;
		TextAlign align = TextAlign::Left;
	};

	int RowCount() const
	{
		return std::clamp(static_cast<int>(rows.size()), 0, maxRows);
	}

	static std::string Trim(std::string_view s)
	{
		const size_t begin = s.find_first_not_of(" \t");

		if (begin == std::string_view::npos)
		{
			return {};
		}

		const size_t end = s.find_last_not_of(" \t");
		return std::string(s.substr(begin, end - begin + 1));
	}

	// 「S/↓」を「S」「↓」に分ける。空のものは飛ばす
	static std::vector<std::string> SplitKeys(const std::string& keys)
	{
		std::vector<std::string> result;
		size_t begin = 0;

		while (begin <= keys.size())
		{
			const size_t slash = keys.find('/', begin);
			const size_t end = (slash == std::string::npos) ? keys.size() : slash;
			std::string one = Trim(std::string_view(keys).substr(begin, end - begin));

			if (!one.empty())
			{
				result.push_back(std::move(one));
			}

			if (slash == std::string::npos)
			{
				break;
			}

			begin = slash + 1;
		}

		return result;
	}

	// 絵の継ぎ目がずれないよう、幅は 2px（1 ドット）単位にそろえる
	static float RoundUpEven(const float v)
	{
		return std::ceil(v * 0.5f) * 2.f;
	}

	void BuildLayout(TextRenderer& text)
	{
		isLayoutReady = true;
		pieces.clear();
		texts.clear();

		float panelWidth = minPanelWidthPx;

		for (int i = 0; i < RowCount(); ++i)
		{
			const Row& row = rows[i];
			const float rowTop = padTopPx + rowHeightPx * static_cast<float>(i);
			float x = padSidePx;
			bool hasItem = false;

			const std::vector<std::string> keys = SplitKeys(row.keys);

			for (size_t k = 0; k < keys.size(); ++k)
			{
				if (k > 0)
				{
					x += gapSmallPx;

					if (!row.joiner.empty())
					{
						texts.push_back({ row.joiner, x, rowTop + textTopPx, TextAlign::Left });
						x += text.Measure(row.joiner).x + gapSmallPx;
					}
				}

				const float keyWidth = (std::max)(keyMinWidthPx, RoundUpEven(text.Measure(keys[k]).x + keyPadPx * 2.f));

				pieces.push_back({ L"../../assets/ui_keycap_l.png", x, rowTop, keyEdgePx, keyHeightPx, 21 });
				pieces.push_back({ L"../../assets/ui_keycap_m.png", x + keyEdgePx, rowTop, keyWidth - keyEdgePx * 2.f, keyHeightPx, 21 });
				pieces.push_back({ L"../../assets/ui_keycap_r.png", x + keyWidth - keyEdgePx, rowTop, keyEdgePx, keyHeightPx, 21 });
				texts.push_back({ keys[k], x + keyWidth * 0.5f, rowTop + textTopPx, TextAlign::Center });

				x += keyWidth;
				hasItem = true;
			}

			if (row.mark != Mark::None)
			{
				if (hasItem)
				{
					x += gapSmallPx;
				}

				// 点は 4 ドット、棒は 16 ドット（gen_tutorial.py の mark_tap / mark_hold）
				const bool isHold = row.mark == Mark::Hold;
				const float markWidth = isHold ? 32.f : 8.f;

				pieces.push_back({
					isHold ? L"../../assets/ui_mark_hold.png" : L"../../assets/ui_mark_tap.png",
					x, rowTop + markTopPx, markWidth, 8.f, 21 });

				x += markWidth;
				hasItem = true;
			}

			if (!row.label.empty())
			{
				if (hasItem)
				{
					x += gapLabelPx;
				}

				texts.push_back({ row.label, x, rowTop + textTopPx, TextAlign::Left });
				x += text.Measure(row.label).x;
			}

			panelWidth = (std::max)(panelWidth, x + padSidePx);
		}

		panelWidthPx = RoundUpEven(panelWidth);
		panelHeightPx = padTopPx + rowHeightPx * static_cast<float>((std::max)(1, RowCount())) + padBottomPx;

		// 板は 9 つの絵を並べる。角はそのまま、辺と真ん中は伸ばす
		const float c = panelCornerPx;
		const float midW = panelWidthPx - c * 2.f;
		const float midH = panelHeightPx - c * 2.f;

		const PieceRect panel[] =
		{
			{ L"../../assets/ui_tutorial_panel_tl.png", 0.f,               0.f,                c,    c,    20 },
			{ L"../../assets/ui_tutorial_panel_t.png",  c,                 0.f,                midW, c,    20 },
			{ L"../../assets/ui_tutorial_panel_tr.png", panelWidthPx - c,  0.f,                c,    c,    20 },
			{ L"../../assets/ui_tutorial_panel_l.png",  0.f,               c,                  c,    midH, 20 },
			{ L"../../assets/ui_tutorial_panel_c.png",  c,                 c,                  midW, midH, 20 },
			{ L"../../assets/ui_tutorial_panel_r.png",  panelWidthPx - c,  c,                  c,    midH, 20 },
			{ L"../../assets/ui_tutorial_panel_bl.png", 0.f,               panelHeightPx - c,  c,    c,    20 },
			{ L"../../assets/ui_tutorial_panel_b.png",  c,                 panelHeightPx - c,  midW, c,    20 },
			{ L"../../assets/ui_tutorial_panel_br.png", panelWidthPx - c,  panelHeightPx - c,  c,    c,    20 },
		};

		// 板を先に（奥に）置く
		pieces.insert(pieces.begin(), std::begin(panel), std::end(panel));
	}

	DirectX::XMFLOAT2 PanelTopLeft() const
	{
		const DirectX::XMFLOAT3 pos = owner->GetTransform()->GetPosition();
		const float signTop = pos.y + std::abs(owner->GetTransform()->GetScale().y) * 0.5f;

		// せり上がり：出し始めは少し下から。
		// 1px 単位にそろえないと、9 つに切った板の継ぎ目に細い線が出ることがある
		const float t = popDuration > 0.f ? popTimer / popDuration : 1.f;
		const float rise = std::round((1.f - t) * popDistance);

		return { pos.x - panelWidthPx * 0.5f, signTop + gapAboveSign + panelHeightPx - rise };
	}

	void Touch(const GameObject& other)
	{
		if (other.GetTag() == ObjectTag::PLAYER)
		{
			showTimer = lingerDuration;
		}
	}

	void CreatePopup()
	{
		hasPopup = true;

		Scene* scene = owner->GetContext().gameScene;

		if (scene == nullptr)
		{
			return;
		}

		for (const PieceRect& piece : pieces)
		{
			GameObject* object = scene->Add2DObject();

			if (object == nullptr)
			{
				continue;
			}

			object->SetName("TutorialPopup");

			AnimatorComponent& partAnim = object->AddComponent<AnimatorComponent>(object->GetRenderer());
			partAnim.SetRenderLayer(RenderLayer::Default);

			// プレイヤーより手前に出す
			partAnim.SetSortOrder(piece.sortOrder);
			partAnim.SetStatic(piece.path);
			partAnim.SetEnabled(false);

			// SetStatic は画像の大きさでスケールを入れるので、伸ばす大きさで上書きする
			object->GetTransform()->SetScale({ piece.w, piece.h, 1.f });

			parts.push_back({ object, &partAnim, { piece.x, piece.y }, { piece.w, piece.h } });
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
	bool flipX = false;

	// BuildLayout で決めた並び
	bool isLayoutReady = false;
	float panelWidthPx = minPanelWidthPx;
	float panelHeightPx = 0.f;
	std::vector<PieceRect> pieces;
	std::vector<TextItem> texts;

	std::vector<Part> parts;
	bool hasPopup = false;
	float showTimer = 0.f;
	float popTimer = 0.f;
};
