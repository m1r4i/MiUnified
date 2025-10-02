#pragma once
#include <Ultralight/Ultralight.h>
#pragma comment(lib, "Ultralight.lib")
#pragma comment(lib, "AppCore.lib")
#pragma comment(lib, "UltralightCore.lib")
#pragma comment(lib, "WebCore.lib")

class UltralightSystem {
public:
    static void Initialize();      // アプリ起動時に呼ぶ
    static void Shutdown();        // アプリ終了時に呼ぶ
    static ultralight::Renderer* Renderer();

private:
    static ultralight::RefPtr<ultralight::Renderer> renderer_;
};