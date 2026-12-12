#pragma once

#include <algorithm>
#include <chrono>

#include "GameObject.h"
#include "MonoBehavior.h"
#include "ObjectTags.h"
#include "PlayerController.h"
#include "TextRenderer.h"
#include "WindowSettings.h"

// ゴール。プレイヤーが触れると「CLEAR!」を出し、そのあと暗転して
// 対応づけたスタート地点（StartPointComponent）へ飛ばす。
//
// 以前はタイトルへ戻していたが、ステージを続けて遊べるよう、スタート地点へ戻す形に変えた。
// 行き先は番号（targetStartId）で持つ。スタート地点の旗の番号と同じものへ飛ぶ
class GoalComponent :public MonoBehavior
{
public:
	// 飛ぶ先のスタート地点の番号。編集モードのインスペクターで選び、シーンの JSON に保存する
	int targetStartId = 1;

	void OnCollisionEnter2D(const GameObject& other)override
	{
		TryClear(other);
	}

	// 最初から重なっていた（ゴールの上に開始位置がある）ときも反応するように
	void OnCollisionStay2D(const GameObject& other)override
	{
		TryClear(other);
	}

	// 「CLEAR!」の文字。GameScene::OnDrawUI から毎フレーム呼ぶ
	static void DrawClearMessage(TextRenderer& text)
	{
		const double elapsed = Now() - clearStartTime;

		if (clearStartTime <= 0.0 || elapsed < 0.0 || elapsed > messageDuration)
		{
			return;
		}

		// 出始めの 0.15 秒で大きい所から縮めて「ポン」と出し、最後の 0.3 秒で薄くして消す
		const float popIn = static_cast<float>((std::min)(1.0, elapsed / 0.15));
		const float scale = 5.f + (1.f - popIn) * 2.f;
		const float alpha = static_cast<float>((std::min)(1.0, (messageDuration - elapsed) / 0.3));

		// 画面の上から 3 割ほど。ダッシュのオーブの文字と同じ高さで、プレイヤーに重ならない
		text.DrawScreen(
			"CLEAR!",
			{ WIN_WIDTH * 0.5f, WIN_HEIGHT * 0.28f },
			{ 1.f, 0.83f, 0.3f, alpha }, scale, TextAlign::Center);
	}

private:
	// 文字を出しておく時間。暗転が閉じきるまで（クリア演出 + 暗転の閉じる時間 0.45 秒）出しておく
	static constexpr double messageDuration = PlayerController::goalClearDuration + 0.45;

	void TryClear(const GameObject& other)
	{
		if (other.GetTag() != ObjectTag::PLAYER || owner == nullptr)
		{
			return;
		}

		auto* player = const_cast<PlayerController*>(other.GetComponent<PlayerController>());

		// 演出中や暗転中にまた触れても始め直さない。
		// 飛んだあとは旗の前にいるので、もう一度ゴールまで来れば何度でもクリアできる
		if (player == nullptr || player->IsGoalClearing())
		{
			return;
		}

		player->BeginGoalClear(targetStartId);

		if (player->IsGoalClearing())
		{
			clearStartTime = Now();
		}
	}

	// 文字の表示はゴールごとの Update ではなく時刻で数える（DashOrbComponent と同じ）
	static double Now()
	{
		using namespace std::chrono;
		return duration<double>(steady_clock::now().time_since_epoch()).count();
	}

	static inline double clearStartTime = 0.0;
};
