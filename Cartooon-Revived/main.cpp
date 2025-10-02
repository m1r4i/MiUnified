// Include ProjectSettings
#include "ProjectDefine.h"

// Include MiUnified Framework
#include "MiUnified/Logger/DebugLog.h"
#define _WINSOCKAPI_
#include "MiUnified/Utilities/CharConvert.h"
#include "MiUnified/Kernel/Application/Application.h"
#include "MiUnified/Scene/SceneManager.h"
#include "MiUnified/Kernel/Graphics/Renderer/RenderContext.h"

// Include Basic Windows API / std functions
#include <Windows.h>
#include <stdio.h>
#include <exception>
#include <filesystem>
#include <combaseapi.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "DirectXTK.lib")
#pragma comment(lib, "DirectXTex.lib")


// Include Scenes
#include "Scene/TitleScene.h"


//--- プロトタイプ宣言
LRESULT CALLBACK WndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam);
void SetupTerminateHandler();
void SetupCrashHandler();


//--- エントリポイント
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
    // dbg::Logger::Initialize(DEBUG_LOG_SERVER_ADDR, DEBUG_LOG_SERVER_PORT, DEBUG_PERFORMANCE_SERVER_ADDR, DEBUG_PERFORMANCE_SERVER_PORT, PROJECT_TITLE, DEBUG_PROJECT_CLIENTID); // リモートロガー
    dbg::Logger::Initialize(PROJECT_TITLE, DEBUG_PROJECT_CLIENTID); // ローカルロガー

    dbg::Logger::SetMinLevel(dbg::Level::Info);


    // カレントディレクトリを出力
    {
        wchar_t buf[MAX_PATH];
        DWORD len = GetCurrentDirectoryW(MAX_PATH, buf);
        if (len > 0) {
            DBG_INFO("CurrentDirectory: " + ToString(buf));
        }
        else {
            DBG_ERROR("Failed to get current directory");
        }
    }


    DBG_INFO("Application preparing...");
    SetupTerminateHandler(); 
    SetupCrashHandler();    
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr)) {
        DBG_ERROR("COM Initialize failed.");
        return 1;
    }

	//--- アプリケーション
    Application::AppManager app = Application::AppManager();
    app.Init(hInstance);

    //--- レンダーコンテキストの生成
    GameObjectSystem::RenderContext rctx;
    rctx.pDDevice = app.GetDDevice();


	//--- SceneManager初期化
    Scene::SceneManager& manager = Scene::SceneManager::Instance();
    manager.Initialize();
    manager.RegisterScene("Title", std::make_unique<TitleScene>(rctx));
	manager.SetFirstScene("Title");

    app.Start();
    app.UnInit();

    CoUninitialize();

    //--- 修了処理
    DBG_INFO("Application shutdown...");
	dbg::Logger::Shutdown();
	return 0;
}


//--- terminate ハンドラ
void SetupTerminateHandler() {
    std::set_terminate([] {
        try {
            if (std::current_exception())
                std::rethrow_exception(std::current_exception());
        }
        catch (const std::exception& e) {
            DBG_ERROR(std::string("Unhandled C++ exception: ") + e.what());
        }
        catch (...) {
            DBG_ERROR("Unhandled unknown C++ exception");
        }

        dbg::Logger::Shutdown();
        std::_Exit(1);
        });
}

//--- SEH クラッシュハンドラ
LONG WINAPI CrashHandler(EXCEPTION_POINTERS* ExceptionInfo) {
    DWORD code = ExceptionInfo->ExceptionRecord->ExceptionCode;

    // 文字列化
    std::string msg;
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION: msg = "Crash: Access Violation"; break;
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED: msg = "Crash: Array Bounds Exceeded"; break;
    case EXCEPTION_BREAKPOINT: msg = "Crash: Breakpoint"; break;
    case EXCEPTION_DATATYPE_MISALIGNMENT: msg = "Crash: Datatype Misalignment"; break;
    case EXCEPTION_FLT_DIVIDE_BY_ZERO: msg = "Crash: Float Divide by Zero"; break;
    case EXCEPTION_INT_DIVIDE_BY_ZERO: msg = "Crash: Int Divide by Zero"; break;
    default:
        msg = "Crash: Unknown SEH exception code 0x" + std::to_string(code);
        break;
    }

    DBG_ERROR(msg);
    dbg::Logger::Shutdown();

    return EXCEPTION_EXECUTE_HANDLER;
}

//--- クラッシュハンドラの設定
void SetupCrashHandler() {
    SetUnhandledExceptionFilter(CrashHandler);
}

//--- ウィンドウプロシージャ
LRESULT WndProc(HWND hWnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (msg == WM_CLOSE) {
        DestroyWindow(hWnd); 
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        DBG_INFO("WM_DESTROY detected on WndProc");
        return 0;
    }
    return DefWindowProc(hWnd, msg, wparam, lparam);
}