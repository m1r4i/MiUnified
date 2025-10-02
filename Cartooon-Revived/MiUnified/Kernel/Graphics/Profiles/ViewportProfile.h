#pragma once
#include <d3d11.h>

namespace DX11Device {
    namespace Profiles {

        /// <summary>
        /// ViewportとScissorRectのセットを表す
        /// </summary>
        struct ViewportProfileDesc {
            float x = 0.0f;
            float y = 0.0f;
            float width = 1920.0f;
            float height = 1080.0f;
            float minDepth = 0.0f;
            float maxDepth = 1.0f;

            bool enableScissor = false;
            RECT scissorRect = { 0,0,0,0 };
        };

        class ViewportProfile {
        public:
            ViewportProfile(const ViewportProfileDesc& _desc);

            /// <summary>
            /// D3D11_VIEWPORTに変換
            /// </summary>
            D3D11_VIEWPORT ToD3DViewport() const;

            /// <summary>
            /// DeviceContextへ適用
            /// </summary>
            void Bind(ID3D11DeviceContext* ctx) const;

            const ViewportProfileDesc& GetDesc() const { return desc_; }

        private:
            ViewportProfileDesc desc_;
        };
    }
}
