#pragma once

#include <Windows.h>
#include <string>

class Window {
public:
    Window(const std::wstring& _title, int _width, int _height, bool _fullscreen = false);
    ~Window();

    void Show();
    void PollEvents();     // Windows メッセージ処理
    bool ShouldClose() const;

    void SetTitle(const std::wstring& _title);
    void Resize(int _width, int _height);
    void ToggleFullscreen();

    HWND GetHandle() const { return hWnd_; }
    int GetWidth() const { return width_; }
    int GetHeight() const { return height_; }

private:
    HWND hWnd_;
    bool fullscreen_;
    int width_, height_;
};