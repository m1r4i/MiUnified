#include "../../../Logger/DebugLog.h"
#include "DeviceSelector.h"
#include "sGPUSelectModes.h"


ComPtr<IDXGIAdapter> DX11Device::GPUTools::SelectAdapter(DX11Device::GPUTools::GPU_SELECT_MODE _mode)
{
	ComPtr<IDXGIFactory1> factory;
	if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
		DBG_ERROR("[DDevice] Failed to create DXGIFactory.");
		return nullptr;
	}

	ComPtr<IDXGIAdapter> bestAdapter = nullptr;
	SIZE_T bestVRAM = 0;

	for (UINT i = 0; ; ++i) {
		ComPtr<IDXGIAdapter> adapter;
		if (factory->EnumAdapters(i, &adapter) == DXGI_ERROR_NOT_FOUND)
			break;

		DXGI_ADAPTER_DESC desc;
		adapter->GetDesc(&desc);

		// モードごとの判定
		bool selected = false;
		switch (_mode) {
		case DX11Device::GPUTools::GPU_SELECT_MODE::MOSTMEMORY:
			if (desc.DedicatedVideoMemory > bestVRAM) {
				// 最もVRAMが大きいアダプタを選択
				selected = true;
				bestVRAM = desc.DedicatedVideoMemory;
			}
			break;

		case DX11Device::GPUTools::GPU_SELECT_MODE::NVIDIA:
			if (wcsstr(desc.Description, L"NVIDIA")) selected = true;
			break;
		case DX11Device::GPUTools::GPU_SELECT_MODE::AMD:
			if (wcsstr(desc.Description, L"AMD") || wcsstr(desc.Description, L"Radeon")) selected = true;
			break;
		case DX11Device::GPUTools::GPU_SELECT_MODE::INTEL:
			if (wcsstr(desc.Description, L"Intel")) selected = true;
			break;

		case DX11Device::GPUTools::GPU_SELECT_MODE::DEFAULT:
			// 最初のアダプタをそのまま使う
			if (!bestAdapter) selected = true;
			break;

		default:
			break;
		}

		if (selected) {
			bestAdapter = adapter;
		}
	}

	return bestAdapter;
}