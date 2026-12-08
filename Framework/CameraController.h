#pragma once
#include "MonoBehavior.h"

class Camera2D;


class CameraController : public MonoBehavior
{
public:
	// 画面に映す範囲
	// 通常範囲に対しての比率。編集モードから調整する
	static inline float gameplayViewRange = 0.65f;

	// プレイ中の画面の縦横比（横 ÷ 縦）。編集モードから調整する。
	// ウィンドウ（16:9）と違う比率にすると、入りきらない側に黒い帯が入る
	static inline float gameplayAspect = 16.0f / 9.0f;

	// ウィンドウ（論理 1920×1080、左上原点）の中で、
	// プレイ中のゲーム画面が占める四角形。縦横比を保ったまま入る一番大きいもの
	struct ScreenRect
	{
		float x;
		float y;
		float width;
		float height;
	};

	static ScreenRect GetGameplayScreenRect();

	// プレイ中に画面へ映るワールドの広さ（ズームと縦横比の両方を入れたもの）
	static DirectX::XMFLOAT2 GetGameplayViewSize();

	// カメラが追従する速さ。大きくすると速く、小さくするとゆっくり動く
	float followSharpness = 8.0f;

	// 部屋が切り替わるときにかける時間
	float transitionDuration = 0.60f;


	void Awake() override;
	void LateUpdate(float deltaTime) override;

	////シーン遷移注かどうかの確認
	bool IsTransitioning() const
	{
		return isTransitioning;
	}

	//リトライなどのときプレイヤーへカメラを即座に合わせる
	void SnapToTarget();

private:
	int FindRoom(const DirectX::XMFLOAT3& position)  const;

	DirectX::XMFLOAT2 ClampToRoom(DirectX::XMFLOAT2 position, int roomIndex) const;

	Camera2D* camera = nullptr;
	int currentRoom = -1;

	DirectX::XMFLOAT2 transitionStart = {};
	DirectX::XMFLOAT2 transitionTarget = {};

	float viewWidth = 1366.0f;
	float viewHeight = 768.0f;

	float transitionTimer = 0.0f;

	bool isTransitioning = false;
};
