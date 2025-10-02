#include "Window.h"
#include <Windows.h>
#include "../../../ProjectDefine.h"

extern LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);

Window::Window(const std::wstring& _title, int _width, int _height, bool _fullscreen)
    : fullscreen_(_fullscreen), width_(_width), height_(_height) {
    WNDCLASS wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandle(nullptr);
    wc.lpszClassName = PROJECT_NAME;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    RegisterClass(&wc);

    DWORD style = WS_OVERLAPPEDWINDOW;
    if (!_fullscreen) {
        style &= ~WS_MAXIMIZEBOX;
    }
    else {
        style = WS_POPUP;
    }

    hWnd_ = CreateWindowEx(
        0,
        wc.lpszClassName,
        _title.c_str(),
        style,
        CW_USEDEFAULT, CW_USEDEFAULT,
        _width, _height,
        nullptr, nullptr,
        wc.hInstance, nullptr
    );

    if (!_fullscreen) {
        // 最大化ボタンを削除した後にフレームを再描画
        LONG s = GetWindowLong(hWnd_, GWL_STYLE);
        s &= ~WS_MAXIMIZEBOX;
        SetWindowLong(hWnd_, GWL_STYLE, s);
        SetWindowPos(hWnd_, nullptr, 0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}

Window::~Window() {
    if (hWnd_) {
        DestroyWindow(hWnd_);
        hWnd_ = nullptr;
    }
}

void Window::Show() {
    if (hWnd_) {
        if (fullscreen_) {
            // 完全フルスクリーンの時だけ普通に表示
            ShowWindow(hWnd_, SW_SHOW);
        }
        else {
            // 通常ウィンドウを最大化状態で表示
            ShowWindow(hWnd_, SW_SHOWMAXIMIZED);
        }
        UpdateWindow(hWnd_);
    }
}

void Window::PollEvents() {
    MSG msg;
    while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
}

bool Window::ShouldClose() const {
    MSG msg;
    return PeekMessage(const_cast<MSG*>(&msg), nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE) != 0;
}

void Window::SetTitle(const std::wstring& _title) {
    if (hWnd_) {
        SetWindowText(hWnd_, _title.c_str());
    }
}

void Window::Resize(int _width, int _height) {
    if (hWnd_) {
        width_ = _width;
        height_ = _height;
        SetWindowPos(hWnd_, nullptr, 0, 0, _width, _height, SWP_NOZORDER | SWP_NOMOVE);
    }
}

void Window::ToggleFullscreen() {
    if (!hWnd_) return;

    fullscreen_ = !fullscreen_;

    LONG style = fullscreen_ ? WS_POPUP : (WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX);
    SetWindowLong(hWnd_, GWL_STYLE, style);
    SetWindowPos(hWnd_, nullptr, 0, 0, width_, height_, SWP_NOZORDER | SWP_NOMOVE | SWP_FRAMECHANGED);
}

// TODO: プリセットを作成