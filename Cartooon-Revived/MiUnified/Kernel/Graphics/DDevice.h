#pragma once

#include <Windows.h>
#include <d3d11.h>
#include "../../Utilities/ComPtr.h"

#include "../Window/Window.h"
#include "sGraphicSettings.h"
#include "GPUTools/sGPUSelectModes.h"
#include "GPUTools/DeviceSelector.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace DX11Device {
    /// <summary>
    /// デバイスクラス, GPUと直接対話する唯一のクラスにする
    /// </summary>
    class DDevice {
    public:
        /// <summary>
        /// デバイスの作成
        /// </summary>
        /// <param name="_window">Windowクラス</param>
        /// <param name="_mode">デバイスの選択モード</param>
        /// <param name="_settings">グラフィック設定</param>
        DDevice(Window& _window, const GPUTools::GPU_SELECT_MODE _mode, const GraphicSettings& _settings);

        /// <summary>
        /// デバイスの破棄とメモリの解放
        /// </summary>
        ~DDevice();

        /// <summary>
        /// 描画の前準備: レンダーターゲットのクリア
        /// </summary>
        void BeginFrame();

        /// <summary>
        /// 描画の後処理: スワップチェインのプレゼンテーション
        /// </summary>
        void EndFrame();

        /// <summary>
        /// Window変更時に呼び出し, Windowのサイズ変更時に呼び出される, デベロッパが呼ぶことは想定していない, 重い
        /// </summary>
        /// <param name="_width"></param>
        /// <param name="_height"></param>
        void OnResize(int _width, int _height);

        /// <summary>
        /// 設定の切り替え: 変更があった箇所のみ変更されるため速度は比較的早い, デベロッパが呼ぶのはこっち
        /// </summary>
        /// <param name="settings"></param>
        void ApplySettings(const GraphicSettings& _settings); // 設定の再適用

        // 描画先を外部から切り替える
        void SetExternalRenderTarget(
            ID3D11RenderTargetView* rtv,
            ID3D11DepthStencilView* dsv);

        void CreateDepth(int w, int h);

        // デフォルトに戻す（バックバッファへ）
        void ResetToBackBuffer();

        ID3D11RenderTargetView* GetDefaultRTV() const { return renderTargetView_.Get(); }

        /// <summary>
        /// 現在の設定を取得, コピーして一部のみ変更などを想定
        /// </summary>
        /// <returns></returns>
        const GraphicSettings& GetSettings() const { return settings_; }

        /// <summary>
        /// デバイスのComPtrを取得
        /// </summary>
        /// <returns></returns>
        ComPtr<ID3D11Device> GetDevice();

        /// <summary>
        /// デバイスコンテキストのComPtrを取得
        /// </summary>
        /// <returns></returns>
        ComPtr<ID3D11DeviceContext> GetContext();

		/// <summary>
		/// デバイス名の取得
		/// </summary>
        std::wstring GetDeviceName();

    private:

        void InitDirectX(); // グラフィックデバイスとスワップチェーンの作成

        void Cleanup(); // クリーンアップ用関数

        void CreateRenderTarget(); // レンダーターゲットビューの作成

        ComPtr<ID3D11Device> device_;

        ComPtr<ID3D11DeviceContext> context_;

        ComPtr<IDXGISwapChain> swapChain_;

        ComPtr<ID3D11RenderTargetView> renderTargetView_;

        // 現在の描画先を保持する（外部差し替え用）
        ID3D11RenderTargetView* currentRTV_ = nullptr;
        ID3D11DepthStencilView* currentDSV_ = nullptr;

        ComPtr<ID3D11Texture2D> depthTex_;
        ComPtr<ID3D11DepthStencilView> dsv_;
        ComPtr<ID3D11DepthStencilState> dsState_;

        ComPtr<ID3D11RasterizerState> rsState_;

        DXGI_SWAP_CHAIN_DESC swapChainDesc_;

        Window& window_;

        GPUTools::GPU_SELECT_MODE mode_;

        GraphicSettings settings_;
    };
};