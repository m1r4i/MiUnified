#pragma once

#include "../Graphics/DDevice.h"
#include "../Window/Window.h"
#include <Windows.h>

namespace Application {
	class AppManager {
	public:
		AppManager() : hInstance_(nullptr), hWnd_(nullptr) {}
		~AppManager() = default;

		HINSTANCE GetHInstance() const { return hInstance_; }
		HWND GetHWnd() const { return hWnd_; }

		void Init(HINSTANCE hInstance);
		void Start();
		void UnInit();

		DX11Device::DDevice* GetDDevice() const { return pDevice; };
	private:
		Window* win;
		HINSTANCE hInstance_;
		HWND hWnd_;
		DX11Device::GPUTools::GPU_SELECT_MODE mode;
		DX11Device::DDevice* pDevice;
	};
}