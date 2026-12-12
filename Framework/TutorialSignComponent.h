#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

#include "AnimatorComponent.h"
#include "GameObject.h"
#include "MonoBehavior.h"
#include "ObjectTags.h"
#include "RenderLayer.h"

// チュートリアルの看板（1 マス）。画面にキー（Z など）を大きく出す。
// プレイヤーが触れている間は画面が青く光り、「押す」なら文字が押し込まれる動き、
//「押し続ける」なら押し込んだまま、を見せる。
//
// 以前は触れると上に説明の板（キー・点か棒・説明）を出していたが、
// 板を読む間は足が止まるので、看板そのものに大きく出す形にした。
//
// キーは行（rows）の「キー」に書く。「/」で区切ったものや 2 行目以降も、順番に切り替えて出す
//（例：キー「S/↓」→ S と ↓ を交互に出す）。中身は編集モードのインスペクターで書き換える
//（シーンの JSON に保存。SceneLayout の tutorialSettings）。
// 「つなぎ」と「説明」は板を出していたころの名残で、今は画面に出さない（保存はそのまま残す）。
//
// 文字はフォントでは書かず、看板の絵に描いてある（tools/gen_tutorial.py）。
// フォントを大きくするとぼやけ、プレイヤーより手前に出てしまうため。
// 絵は横にキーの文字、縦に状態（消えている・点いている・押し込み、それぞれ左右反転あり）を並べてある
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

	// 絵の並び。tools/gen_tutorial.py の GLYPH_ORDER（横）と SIGN_ROWS（縦）に合わせる
	static constexpr int glyphCount = 44;
	static constexpr int sheetRows = 6;

	// 初めて置いたときの中身。ダッシュの説明（Z を押し続ける）
	std::vector<Row> rows = { Row{ "Z", "or", Mark::Hold, "ダッシュ" } };

	// 離れてから光を消すまでの時間（秒）。
	// 触れている間だけだと、看板の前を走り抜けたときに一瞬で消えてしまう
	static constexpr float lingerDuration = 1.0f;

	// キーが複数あるとき、1 つを出しておく時間（秒）
	static constexpr double keyCycleSeconds = 1.0;

	//「押す」の看板で、押し込みと戻りを 1 回ずつ出す時間（秒）
	static constexpr double tapCycleSeconds = 0.5;

	// 今あるすべての看板。GameScene::OnDrawUI が画面の絵を切り替えるのに使う。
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
	// 絵ごと反転すると文字まで裏返るので、反転した形の行を使う（UpdateScreen）
	bool IsFlipX() const
	{
		return flipX;
	}

	void SetFlipX(const bool inFlip)
	{
		flipX = inFlip;
		shownFrame = -1;
	}

	void Update(const float deltaTime) override
	{
		showTimer = (std::max)(0.f, showTimer - deltaTime);
	}

	void OnCollisionEnter2D(const GameObject& other) override
	{
		Touch(other);
	}

	void OnCollisionStay2D(const GameObject& other) override
	{
		Touch(other);
	}

	// 画面に出すコマを選ぶ。GameScene::OnDrawUI から毎フレーム呼ぶ。
	// 編集モードではコンポーネントの Update が来ないが、ここは呼ばれるので、
	// 編集中もキーを書き換えればすぐ看板に出る
	void UpdateScreen()
	{
		if (anim == nullptr)
		{
			return;
		}

		const double now = Now();

		// 出すキーを全部の行から集める
		struct Entry
		{
			int glyph;
			Mark mark;
		};

		std::vector<Entry> entries;

		for (int i = 0; i < RowCount(); ++i)
		{
			for (const std::string& key : SplitKeys(rows[i].keys))
			{
				entries.push_back({ GlyphIndex(key), rows[i].mark });
			}
		}

		// キーが空のときは「?」を出す。何も出ないと、置いたのに壊れて見える
		if (entries.empty())
		{
			entries.push_back({ unknownGlyph, Mark::None });
		}

		const size_t index = static_cast<size_t>(now / keyCycleSeconds) % entries.size();
		const Entry& entry = entries[index];

		const bool isShown = showTimer > 0.f;
		bool isPressed = false;

		if (isShown)
		{
			if (entry.mark == Mark::Hold)
			{
				isPressed = true;
			}
			else if (entry.mark == Mark::Tap)
			{
				isPressed = std::fmod(now, tapCycleSeconds) >= tapCycleSeconds * 0.5;
			}
		}

		int row = isShown ? (isPressed ? rowPressed : rowOn) : rowOff;

		if (flipX)
		{
			row += rowFlipOffset;
		}

		const int frame = row * glyphCount + entry.glyph;

		// 変わったときだけ絵を差し替える
		if (frame != shownFrame)
		{
			anim->SetAnimationRange("Static", frame, frame, 1.f, false);
			shownFrame = frame;
		}
	}

private:
	// 縦の並び（gen_tutorial.py の SIGN_ROWS）。反転したものは 3 行下にある
	static constexpr int rowOff = 0;
	static constexpr int rowOn = 1;
	static constexpr int rowPressed = 2;
	static constexpr int rowFlipOffset = 3;

	// 横の並び（gen_tutorial.py の GLYPH_ORDER）：A〜Z、0〜9、↑↓←→、Shift、Space、Enter、?
	static constexpr int digitGlyph = 26;
	static constexpr int upGlyph = 36;
	static constexpr int downGlyph = 37;
	static constexpr int leftGlyph = 38;
	static constexpr int rightGlyph = 39;
	static constexpr int shiftGlyph = 40;
	static constexpr int spaceGlyph = 41;
	static constexpr int enterGlyph = 42;
	static constexpr int unknownGlyph = 43;

	// キーの名前から、絵の横の番号を出す。大文字小文字は区別しない
	static int GlyphIndex(const std::string& key)
	{
		std::string upper = key;

		for (char& c : upper)
		{
			if (c >= 'a' && c <= 'z')
			{
				c = static_cast<char>(c - 'a' + 'A');
			}
		}

		if (upper.size() == 1)
		{
			const char c = upper[0];

			if (c >= 'A' && c <= 'Z')
			{
				return c - 'A';
			}

			if (c >= '0' && c <= '9')
			{
				return digitGlyph + (c - '0');
			}
		}

		if (upper == "↑" || upper == "UP") { return upGlyph; }
		if (upper == "↓" || upper == "DOWN") { return downGlyph; }
		if (upper == "←" || upper == "LEFT") { return leftGlyph; }
		if (upper == "→" || upper == "RIGHT") { return rightGlyph; }
		if (upper == "SHIFT" || upper == "シフト") { return shiftGlyph; }
		if (upper == "SPACE" || upper == "スペース") { return spaceGlyph; }
		if (upper == "ENTER" || upper == "RETURN" || upper == "エンター") { return enterGlyph; }

		return unknownGlyph;
	}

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

	// キーの切り替えは時刻で数える。編集モードでは Update が来ないので deltaTime で数えられない
	static double Now()
	{
		using namespace std::chrono;
		return duration<double>(steady_clock::now().time_since_epoch()).count();
	}

	void Touch(const GameObject& other)
	{
		if (other.GetTag() == ObjectTag::PLAYER)
		{
			showTimer = lingerDuration;
		}
	}

	AnimatorComponent* anim = nullptr;
	bool flipX = false;
	float showTimer = 0.f;

	// 今出しているコマ（-1 = まだ出していない）
	int shownFrame = -1;
};
