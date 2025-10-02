#pragma once


namespace DX11Device {
    namespace GPUTools {
        /// <summary>
        ///    D3D11DeviceのGPU選択モード
		///    ベンダー指定はデバッグ目的のみで
        ///    メモ: Intel IrisだとDirectX12, 9周りでバグが起こることがあるのでそのデバッグ用
		///    原則はMOSTMEMORYかDEFAULTを使うこと
        /// </summary>
        typedef enum GPU_SELECT_MODE {
            MOSTMEMORY,  // VRAM最大のGPU
            CPU,         // WARPデバイス (CPU)
            NVIDIA,      // NVIDIA製GPU優先
            AMD,         // AMD製GPU優先
            INTEL,       // Intel製GPU優先
            DEFAULT      // DXGIが選ぶデフォルト
        } GPU_SELECT_MODE;
    };
};