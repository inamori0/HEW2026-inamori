#pragma once
#include "Win.h"

#include <d3d11.h>
#include <DirectXMath.h>
#include <wrl.h>

class Bindable;

// 2D カメラに映っているワールド座標の範囲
struct ViewRect2D
{
	DirectX::XMFLOAT2 min;
	DirectX::XMFLOAT2 max;
};

// 論理座標（1920×1080、左上原点）の四角形
struct LogicalRect
{
	float x;
	float y;
	float width;
	float height;
};

struct SpriteData
{
	int flipX;
	int flipY;
	float padding[2];
};

class Renderer
{
	friend class Bindable;
	friend class DebugRenderer;

public:

	int screenWidth;
	int screenHeight;

	Renderer(HWND hWnd, int width, int height, int bufferWidth, int bufferHeight);
	Renderer(const Renderer&) = default;
	Renderer& operator =(const Renderer&) = default;
	~Renderer() = default;

	void BeginFrame(float r, float g, float b);
	void EndFrame();
	void DrawIndexed(UINT count);

	DirectX::XMMATRIX GetView()
	{
		return viewMatrix;
	}

	DirectX::XMMATRIX GetProj()
	{
		return activeProj;
	}

	Microsoft::WRL::ComPtr<ID3D11Device> GetDevice()
	{
		return pDevice;
	}

	Microsoft::WRL::ComPtr<ID3D11DeviceContext> GetContext()
	{
		return pContext;
	}

	void SetDepthEnabled(bool enabled);
	void SetAlphaEnabled(bool enabled);
	void SetSpriteFlip(bool flipX, bool flipY);
	void SetView(DirectX::XMMATRIX inView);

	void Set3DMode();
	void Set2DMode();
	void Set2DViewRange(float range);

	// 2D の正射影を、映すワールドの幅と高さで直接決める（縦横比を変えるとき用）
	void Set2DViewSize(float width, float height);

	// 描く範囲を、ウィンドウの論理座標（1920×1080、左上原点）の四角形に絞る。
	// 縦横比を変えたときに、ゲーム画面の外（黒い帯）へ描かないようにするため
	void SetViewportLogical(float x, float y, float width, float height);

	// 描く範囲をウィンドウ全体に戻す
	void SetViewportFull();

	// ウィンドウに映すのは、論理座標（1920×1080）のうちのこの四角形。
	// プレイ中はウィンドウそのものをゲーム画面の縦横比にするので、
	// 論理座標の作りはそのままにして、映す部分だけを切り出す
	void SetWindowRegion(const LogicalRect& region);
	LogicalRect GetWindowRegion() const
	{
		return windowRegion;
	}

	// ウィンドウの大きさが変わったときに、描き込む先の大きさを合わせ直す
	void ResizeBackBuffer(int width, int height);

	// 現在のビュー行列と 2D 用の正射影から、画面に映っている範囲を求める
	ViewRect2D GetViewRect2D() const;


	void SetEnableScreenSpace(const bool enabled)
	{
		isDrawInScreen = enabled;
	}

	bool IsScreenSpaceEnabled() const
	{
		return isDrawInScreen;
	}

	DirectX::XMMATRIX GetUIProj()
	{
		return uiOrthoMatrix;
	}

private:
	Microsoft::WRL::ComPtr<ID3D11Device> pDevice;
	Microsoft::WRL::ComPtr<ID3D11DeviceContext> pContext;
	Microsoft::WRL::ComPtr<IDXGISwapChain> pSwapChain;
	Microsoft::WRL::ComPtr<ID3D11RenderTargetView> pRTV;
	Microsoft::WRL::ComPtr<ID3D11DepthStencilView> pDSV;

	// depth states
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> pDSStateOn; // 3D DSS ON
	Microsoft::WRL::ComPtr<ID3D11DepthStencilState> pDSStateOff; // 2D DSS off

	// blend states
	Microsoft::WRL::ComPtr<ID3D11BlendState> pBlendOff; // 3D
	Microsoft::WRL::ComPtr<ID3D11BlendState> pBlendAlpha; // 2D

	// buffer for flipX/Y
	Microsoft::WRL::ComPtr<ID3D11Buffer> pCBSpriteData;

	DirectX::XMMATRIX viewMatrix;

	// use ortho for 2D and perspective for 3D
	DirectX::XMMATRIX projMatrix;
	DirectX::XMMATRIX orthoMatrix;
	DirectX::XMMATRIX uiOrthoMatrix;
	DirectX::XMMATRIX activeProj = {};

	bool isDrawInScreen = false;

	// スワップチェーンの実ピクセル数。論理座標から実ピクセルへ直すのに使う
	int backBufferWidth = 0;
	int backBufferHeight = 0;

	// ウィンドウに映している論理座標の範囲（コンストラクタで画面全体にする）
	LogicalRect windowRegion = {};
};