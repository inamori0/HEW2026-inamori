#pragma once
#include <optional>
#include <string>

#include "Keyboard.h"
#include "Mouse.h"
#include "Win.h"
#include "Renderer.h"

class Window
{
private:
	class WindowClass
	{
	public:
		WindowClass();
		~WindowClass();
		WindowClass(const WindowClass&) = delete;
		WindowClass& operator =(const WindowClass&) = delete;

		static const wchar_t* GetName();
		static HINSTANCE GetInstance();

	private:
		static constexpr auto wndClassName = L"DXPractice";
		static WindowClass wndClass;
		HINSTANCE hInstance;
	};

public:
	Window(int width, int height, const wchar_t* name);
	~Window() = default;
	Window(const Window&) = delete;
	Window& operator =(const Window&) = delete;

	void SetTitle(const std::string& title);
	static std::optional<int> ProcessMessages();

	void EnableCursor();
	void DisableCursor();
	bool CursorEnabled() const;

	void GetClientSize(int& outWidth, int& outHeight)const;

	Renderer& GetRenderer();

	// 論理座標（1920×1080）のうち region の部分だけを映すように、
	// ウィンドウの大きさを変える。1 論理ピクセルの大きさは起動時のまま変えず、
	// ウィンドウの中心も動かさない。前と同じ範囲なら何もしない
	void SetLogicalRegion(const LogicalRect& region);

	HWND GetHwnd() const;

public:
	Keyboard keyboard;
	Mouse mouse;

private:
	static LRESULT CALLBACK HandleMsgSetup(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
	static LRESULT CALLBACK HandleMsgInterpret(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
	LRESULT HandleMsg(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

	void ConfineCursor();
	void FreeCursor();
	void ShowCursor();
	void HideCursor();
private:
	POINTS ClientToLogic(POINTS pt) const;

private:
	bool cursorEnabled = true;
	std::vector<BYTE> rawBuffer;

	HWND hWnd;
	int width;
	int height;
	int clientW;
	int clientH;

	// 起動時の、1 論理ピクセルあたりの実ピクセル数。
	// 縦横比を変えてもキャラの見た目の大きさが変わらないように、これを保つ
	float pixelPerLogicX = 1.f;
	float pixelPerLogicY = 1.f;

	// いま映している論理座標の範囲
	LogicalRect logicalRegion = {};
	std::optional<Renderer> renderer;
};
