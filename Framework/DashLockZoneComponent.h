#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include <DirectXMath.h>

#include "GameObject.h"
#include "MonoBehavior.h"

// ダッシュが解除できなくなるゾーン。
// プレイヤーの体の真ん中がこの範囲に入っている間は、ダッシュが解除されない
//（ボタンを離しても、壁にぶつかっても続く。PlayerController::EndDash）。
// ステージ全体の設定「ダッシュを解除できない」（dashCannotEnd）を、この範囲の中だけで効かせるもの。
//
// ほかのオブジェクトの後ろに重ねて置く。当たり判定は通り抜けられるトリガーで、
// 編集モードで選んだり消したりするためだけに持っている。
//
// 入っているかどうかは、プレイヤーが毎フレーム ContainsPoint で聞く。
// プレイヤー側でシーンの全オブジェクトを探すと、毎フレーム 2500 個ほど見ることになって重いので
//（CLAUDE.md の「フレーム落ち」の罠）、ゾーンは作られたときに自分を一覧に載せておく
class DashLockZoneComponent : public MonoBehavior
{
public:
	DashLockZoneComponent()
	{
		Zones().push_back(this);
	}

	~DashLockZoneComponent() override
	{
		std::vector<DashLockZoneComponent*>& zones = Zones();
		zones.erase(std::remove(zones.begin(), zones.end(), this), zones.end());
	}

	DashLockZoneComponent(const DashLockZoneComponent&) = delete;
	DashLockZoneComponent& operator=(const DashLockZoneComponent&) = delete;

	// その点がどれかのゾーンの中にあるか
	static bool ContainsPoint(const DirectX::XMFLOAT2 point)
	{
		for (const DashLockZoneComponent* zone : Zones())
		{
			if (zone->Contains(point))
			{
				return true;
			}
		}

		return false;
	}

private:
	// 範囲は Transform の位置と大きさそのもの（範囲ツールでドラッグした四角）
	bool Contains(const DirectX::XMFLOAT2 point) const
	{
		if (owner == nullptr || !IsEnabled())
		{
			return false;
		}

		const DirectX::XMFLOAT3 position = owner->GetTransform()->GetPosition();
		const DirectX::XMFLOAT3 scale = owner->GetTransform()->GetScale();

		const float halfX = std::abs(scale.x) * 0.5f;
		const float halfY = std::abs(scale.y) * 0.5f;

		return point.x >= position.x - halfX && point.x <= position.x + halfX &&
			point.y >= position.y - halfY && point.y <= position.y + halfY;
	}

	static std::vector<DashLockZoneComponent*>& Zones()
	{
		static std::vector<DashLockZoneComponent*> zones;
		return zones;
	}
};
