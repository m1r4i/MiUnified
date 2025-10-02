#include "../../Logger/DebugLog.h"
#define _WINSOCKAPI_
#include "Application.h"
#include "../../../ProjectDefine.h"



#include "../../Kernel/Graphics/GPUTools/sGPUSelectModes.h"
#include "../../Kernel/Graphics/DDevice.h"
#include "../../Scene/SceneManager.h"  
#include "../Shader/ShaderManager.h"
#include "../../Utilities/PerfMonitor.h"

#include "../../Kernel/Graphics/Ultralight/UltralightSystem.h"

#include <numeric>

namespace Application {
    void AppManager::Init(HINSTANCE hInstance) {
        hInstance_ = hInstance;
        DBG_INFO("MiUnified started.");

        //--- ウィンドウの初期化
        win = new Window(PROJECT_NAME, WINDOW_WIDTH, WINDOW_HEIGHT, false);
        DBG_INFO("Window initialized.");

		win->ToggleFullscreen(); // フルスクリーンに切り替え

        //--- グラフィック初期化
        mode = DX11Device::GPUTools::GPU_SELECT_MODE::MOSTMEMORY;
        GraphicSettings settings;

        pDevice = new DX11Device::DDevice(*win, mode, settings);
        DBG_INFO("DirectX11 Device initialized.");

        //--- シェーダー初期化
        Shader::ShaderManager& shaderManager = Shader::ShaderManager::getInstance();
        shaderManager.Initialize(pDevice);
        shaderManager.RegisterShadersFromConfigFile("ShaderMap.json");

        UltralightSystem::Initialize();
        DBG_INFO("Ultralight System Initialized.");
    }
    void AppManager::Start() {
        DBG_INFO("Shader Manager initialized.");


		//--- パフォーマンスモニタ初期化
        PerfMonitor::Init();
		DBG_INFO("Performance Monitor initialized.");
		

		//--- deltatime計測用
        LARGE_INTEGER freq, prev, now;
        QueryPerformanceFrequency(&freq);
        QueryPerformanceCounter(&prev);

        Scene::SceneManager::Instance().SetCurrentScene(Scene::SceneManager::Instance().GetFirstSceneName(), Scene::SceneFader::Type::NONE, 0.0f);

        // === FPS計測用 ===
        std::deque<float> frameTimes;   // 移動平均用
        const size_t maxSamples = 60;   // 直近60フレーム
        double perfTimer = 0.0;         // 送信タイマー


        //--- ゲームループ
        MSG msg = {};
        while (true) {
            if (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
                if (msg.message == WM_QUIT) {
                    DBG_INFO("Window must be closed due to WM_QUIT");
                    break;
                }
            }

            QueryPerformanceCounter(&now);
            double deltaSec = static_cast<double>(now.QuadPart - prev.QuadPart) / freq.QuadPart;
            prev = now;

            float deltaTime = static_cast<float>(deltaSec);

#ifdef _DEBUG
            // === FPS計算 ===
            frameTimes.push_back(deltaTime);
            if (frameTimes.size() > maxSamples) frameTimes.pop_front();

            float avgFrameTime = std::accumulate(frameTimes.begin(), frameTimes.end(), 0.0f)
                / frameTimes.size();
            int fps = (avgFrameTime > 0.0f) ? static_cast<int>(1.0f / avgFrameTime) : 0;
            double cpu = PerfMonitor::GetProcessCpuUsage();
            double mem = PerfMonitor::GetMemoryUsageMB();

            // === パフォーマンス送信（1秒ごと） ===
            perfTimer += deltaSec;
            if (perfTimer >= 1.0) {
                perfTimer = 0.0;
                dbg::Logger::SendPerf(fps, cpu, mem, pDevice->GetDeviceName());
            }
#endif

			// --- 描画前処理
			pDevice->BeginFrame();

			// --- シーン更新・描画
            Scene::SceneManager::Instance().Update(deltaTime);
            Scene::SceneManager::Instance().Render();

			// --- 描画後処理
			pDevice->EndFrame();

            // --- ウィンドウ描画
            win->Show();
        }
    }

    void AppManager::UnInit() {
        DBG_INFO("Application uninitialiing...");

		delete pDevice;
        DBG_INFO("DirectX11 Device deleted.");

        delete win;
        DBG_INFO("Window deleted.");

        UltralightSystem::Shutdown();
        DBG_INFO("Ultralight System Initialized.");

        DBG_INFO("MiUnified uninitialized.");
    }
}
