#pragma once
#include <d3d11.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

#include "sGPUSelectModes.h"
#include "../../../Utilities/ComPtr.h"

namespace DX11Device {
	namespace GPUTools {
		ComPtr<IDXGIAdapter> SelectAdapter(GPU_SELECT_MODE mode);
	}
};