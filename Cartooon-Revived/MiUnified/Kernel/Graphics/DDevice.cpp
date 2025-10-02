#include "../../Logger/DebugLog.h"

#include "DDevice.h"
#include "../../Utilities/ComPtr.h"


#include <stdexcept>

using namespace DX11Device;

DDevice::DDevice(Window& _window, const GPUTools::GPU_SELECT_MODE _mode, const GraphicSettings& _settings)
	: settings_(_settings), window_(_window), mode_(_mode) {

	InitDirectX();
}

DDevice::~DDevice() {
	Cleanup();
}

void DDevice::InitDirectX() {
	// DirectXの初期化処理
	HWND hWnd = window_.GetHandle();

	// スワップチェーンの設定
	swapChainDesc_ = {};
	swapChainDesc_.BufferCount = 1;
	swapChainDesc_.BufferDesc.Width = settings_.resolutionWidth_;
	swapChainDesc_.BufferDesc.Height = settings_.resolutionHeight_;
	swapChainDesc_.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc_.BufferDesc.ScanlineOrdering = DXGI_MODE_SCANLINE_ORDER_UNSPECIFIED;
	swapChainDesc_.BufferDesc.Scaling = DXGI_MODE_SCALING_UNSPECIFIED;
	swapChainDesc_.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
	swapChainDesc_.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc_.OutputWindow = hWnd;
	swapChainDesc_.SampleDesc.Count = 1;
	swapChainDesc_.Windowed = !settings_.fullscreen_;

	D3D_FEATURE_LEVEL featureLevels[] = {
	D3D_FEATURE_LEVEL_11_1,
	D3D_FEATURE_LEVEL_11_0,
	D3D_FEATURE_LEVEL_10_1,
	D3D_FEATURE_LEVEL_10_0,
	D3D_FEATURE_LEVEL_9_3,
	D3D_FEATURE_LEVEL_9_2,
	D3D_FEATURE_LEVEL_9_1
	};
#ifdef _DEBUG
	UINT createDeviceFlags = D3D11_CREATE_DEVICE_DEBUG;
#else
	UINT createDeviceFlags = 0;
#endif

	// Direct3Dデバイスとコンテキストの作成
	D3D_FEATURE_LEVEL featureLevel;

	ComPtr<IDXGIAdapter> adapter = nullptr;
	HRESULT hr = S_OK;

	// 設定に応じてアダプタを選択, コンセプトとはずれるのでsGraphicSettingsへ移行すること
	if (mode_ == GPUTools::GPU_SELECT_MODE::CPU) {
		// CPUモード(WARPデバイス)
		hr = D3D11CreateDeviceAndSwapChain(
			nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags,
			featureLevels, _countof(featureLevels), D3D11_SDK_VERSION,
			&swapChainDesc_, swapChain_.GetAddressOf(),
			device_.GetAddressOf(), &featureLevel,
			context_.GetAddressOf()
		);
	}
	else {
		// 物理GPUを選ぶモード
		adapter = GPUTools::SelectAdapter(mode_);

		if (adapter) {
			hr = D3D11CreateDeviceAndSwapChain(
				adapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr, createDeviceFlags,
				featureLevels, _countof(featureLevels), D3D11_SDK_VERSION,
				&swapChainDesc_, swapChain_.GetAddressOf(),
				device_.GetAddressOf(), &featureLevel,
				context_.GetAddressOf()
			);
		}
		else {
			// fallback: デフォルトアダプタで作成
			hr = D3D11CreateDeviceAndSwapChain(
				nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags,
				featureLevels, _countof(featureLevels), D3D11_SDK_VERSION,
				&swapChainDesc_, swapChain_.GetAddressOf(),
				device_.GetAddressOf(), &featureLevel,
				context_.GetAddressOf()
			);
		}
	}

	if (FAILED(hr)) {
		DBG_ERROR("Failed to create Direct3D device and swap chain.");
		throw std::runtime_error("Failed to create Direct3D device and swap chain.");
	}
	CreateRenderTarget();
}

void DDevice::CreateDepth(int w, int h) {
	depthTex_.Reset(); dsv_.Reset(); dsState_.Reset();

	// RS ステート作成
	D3D11_RASTERIZER_DESC rsDesc{};
	rsDesc.FillMode = D3D11_FILL_SOLID;
	rsDesc.CullMode = D3D11_CULL_NONE;
	rsDesc.DepthClipEnable = TRUE;
	device_->CreateRasterizerState(&rsDesc, &rsState_);

	D3D11_TEXTURE2D_DESC td = {};
	td.Width = w; td.Height = h;
	td.MipLevels = 1; td.ArraySize = 1;
	td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	td.SampleDesc.Count = 1;
	td.Usage = D3D11_USAGE_DEFAULT;
	td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	device_->CreateTexture2D(&td, nullptr, &depthTex_);
	device_->CreateDepthStencilView(depthTex_.Get(), nullptr, &dsv_);

	D3D11_DEPTH_STENCIL_DESC ds = {};
	ds.DepthEnable = TRUE;
	ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	device_->CreateDepthStencilState(&ds, &dsState_);
}

void DDevice::CreateRenderTarget() {
	// スワップチェーンからレンダーターゲットビューを作成
	ComPtr<ID3D11Texture2D> backBuffer;
	HRESULT hr = swapChain_->GetBuffer(0, IID_PPV_ARGS(backBuffer.GetAddressOf()));
	if (FAILED(hr)) {
		DBG_ERROR("Failed to get back buffer from swap chain.");
		throw std::runtime_error("Failed to get back buffer from swap chain.");
	}

	hr = device_->CreateRenderTargetView(backBuffer.Get(), nullptr, renderTargetView_.GetAddressOf());
	if (FAILED(hr)) {
		DBG_ERROR("Failed to create render target view.");
		throw std::runtime_error("Failed to create render target view.");
	}

	CreateDepth(settings_.resolutionWidth_, settings_.resolutionHeight_);
	context_->OMSetDepthStencilState(dsState_.Get(), 0);
	context_->OMSetRenderTargets(1, renderTargetView_.GetAddressOf(), dsv_.Get());

	context_->RSSetViewports(1, &settings_.viewport_);
}

void DDevice::BeginFrame() {
	// フレーム開始時の処理
	float clearColor[4] = { 0.129411f, 0.235394f, 0.274509f, 1.0f };
	context_->ClearRenderTargetView(renderTargetView_.Get(), clearColor);
	context_->ClearDepthStencilView(dsv_.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	context_->RSSetState(rsState_.Get());
}

void DDevice::EndFrame() {
	// フレーム終了時の処理
	HRESULT hr = swapChain_->Present(settings_.vsyncEnabled_ ? 1 : 0, 0);
	if (FAILED(hr)) {
		DBG_ERROR("Failed to present swap chain.");
		throw std::runtime_error("Failed to present swap chain.");
	}
}

void DDevice::OnResize(int _width, int _height)
{
	renderTargetView_.Reset();
    swapChain_->ResizeBuffers(0, settings_.resolutionWidth_, settings_.resolutionHeight_, DXGI_FORMAT_UNKNOWN, 0);
    ComPtr<ID3D11Texture2D> bb; swapChain_->GetBuffer(0, IID_PPV_ARGS(&bb));
    device_->CreateRenderTargetView(bb.Get(), nullptr, &renderTargetView_);
    CreateDepth(settings_.resolutionWidth_, settings_.resolutionHeight_);
    context_->OMSetDepthStencilState(dsState_.Get(), 0);
    context_->OMSetRenderTargets(1, renderTargetView_.GetAddressOf(), dsv_.Get());

	// Viewport 更新
	D3D11_VIEWPORT vp = {};
	vp.TopLeftX = 0;
	vp.TopLeftY = 0;
	vp.Width = static_cast<float>(_width);
	vp.Height = static_cast<float>(_height);
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	context_->RSSetViewports(1, &vp);
}

ComPtr<ID3D11Device> DDevice::GetDevice() {
	return device_;
}

ComPtr<ID3D11DeviceContext> DDevice::GetContext() {
	return context_;
}

void DDevice::ApplySettings(const GraphicSettings& _newSettings)
{
	bool needResize = false;
	bool needFullscreenToggle = false;
	bool needViewportUpdate = false;
	bool needDepthStencilUpdate = false;
	bool needBlendUpdate = false;

	// ==== 1. 解像度変更・フルスクリーン判定 ====
	if (settings_.resolutionWidth_ != _newSettings.resolutionWidth_ ||
		settings_.resolutionHeight_ != _newSettings.resolutionHeight_)
	{
		needResize = true;
	}

	if (settings_.fullscreen_ != _newSettings.fullscreen_)
	{
		needFullscreenToggle = true; // swapChain->SetFullscreenState() が必要
		needResize = true;           // 基本的にリサイズも必要になる
	}

	// ==== 2. ビューポート変更判定 ====
	if (memcmp(&settings_.viewport_, &_newSettings.viewport_, sizeof(D3D11_VIEWPORT)) != 0)
	{
		needViewportUpdate = true;
	}

	// ==== 3. 深度ステンシル判定 ====
	if (memcmp(&settings_.depthStencilDesc_, &_newSettings.depthStencilDesc_, sizeof(D3D11_DEPTH_STENCIL_DESC)) != 0)
	{
		needDepthStencilUpdate = true;
	}

	// ==== 4. ブレンド判定 ====
	if (memcmp(&settings_.blendDesc_, &_newSettings.blendDesc_, sizeof(D3D11_BLEND_DESC)) != 0)
	{
		needBlendUpdate = true;
	}

	// ==============================
	// 差分があれば必要な処理だけ実行
	// ==============================

	// --- フルスクリーン切替 ---
	if (needFullscreenToggle)
	{
		HRESULT hr = swapChain_->SetFullscreenState(_newSettings.fullscreen_, nullptr);
		if (FAILED(hr)) {
			DBG_ERROR("[DDevice] Fullscreen toggle failed.");
		}
	}

	// --- 解像度変更 (リサイズ) ---
	if (needResize)
	{
		OnResize(_newSettings.resolutionWidth_, _newSettings.resolutionHeight_);
	}

	// --- ビューポート更新 ---
	if (needViewportUpdate)
	{
		context_->RSSetViewports(1, &_newSettings.viewport_);
	}

	// --- 深度ステンシル再生成 ---
	if (needDepthStencilUpdate)
	{
		ComPtr<ID3D11DepthStencilState> dsState;
		HRESULT hr = device_->CreateDepthStencilState(&_newSettings.depthStencilDesc_, &dsState);
		if (SUCCEEDED(hr)) {
			context_->OMSetDepthStencilState(dsState.Get(), 1);
		}
		else {
			DBG_ERROR("[DDevice] Failed to create DepthStencilState.");
		}
	}

	// --- ブレンド再生成 ---
	if (needBlendUpdate)
	{
		ComPtr<ID3D11BlendState> blendState;
		HRESULT hr = device_->CreateBlendState(&_newSettings.blendDesc_, &blendState);
		if (SUCCEEDED(hr)) {
			FLOAT blendFactor[4] = { 1,1,1,1 };
			context_->OMSetBlendState(blendState.Get(), blendFactor, 0xffffffff);
		}
		else {
			DBG_ERROR("[DDevice] Failed to create BlendState.");
		}
	}

	// 最後に現在の設定を更新
	settings_ = _newSettings;
}

void DDevice::SetExternalRenderTarget(ID3D11RenderTargetView* rtv, ID3D11DepthStencilView* dsv)
{
	currentRTV_ = rtv;
	currentDSV_ = dsv;
	context_->OMSetRenderTargets(1, &currentRTV_, currentDSV_);
}

void DDevice::ResetToBackBuffer()
{
	currentRTV_ = renderTargetView_.Get();
	currentDSV_ = nullptr;
	context_->OMSetRenderTargets(1, &currentRTV_, currentDSV_);
}


std::wstring DDevice::GetDeviceName() {
	IDXGIDevice* dxgiDevice = nullptr;
	if (FAILED(device_->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice)))
		return L"";

	IDXGIAdapter* adapter = nullptr;
	if (FAILED(dxgiDevice->GetAdapter(&adapter))) {
		dxgiDevice->Release();
		return L"";
	}

	DXGI_ADAPTER_DESC desc;
	adapter->GetDesc(&desc);

	adapter->Release();
	dxgiDevice->Release();

	return desc.Description;
}

void DDevice::Cleanup() {
	// リソースの解放
	renderTargetView_.Reset();
	swapChain_.Reset();
	context_.Reset();
	device_.Reset();
}
// ここで必要なリソースを解放する