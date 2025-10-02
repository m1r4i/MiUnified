#pragma once
#include "../../../../MiUnified/Logger/DebugLog.h"
#include "../../../../MiUnified/Utilities/ComPtr.h"

#include "../../../../MiUnified/GameObject/Components/Renderer/Renderer.h"
#include "../../../../MiUnified/Kernel/Graphics/Renderer/RenderQueue.h"
#include "../../../../MiUnified/GameObject/GameObject.h"
#include "../../../../MiUnified/GameObject/Resource/MeshBuffer.h"
#include "../../../../MiUnified/GameObject/Components/Transform/Transform.h"

#include <DirectXMath.h>
#include <SimpleMath.h>
#include <filesystem>

#include <Ultralight/View.h>
#include <Ultralight/platform/Surface.h>

#pragma comment(lib, "Ultralight.lib")
#pragma comment(lib, "AppCore.lib")
#pragma comment(lib, "UltralightCore.lib")
#pragma comment(lib, "WebCore.lib")

namespace GameObjectSystem::Renderer {

    // ==========================
    // WidgetRenderer
    // ==========================
    // Ultralight でレンダリングした HTML ビューをテクスチャ化し
    // 2D ウィジェットとして描画するためのコンポーネント
    class WidgetRenderer : public Renderer {
    public:
        // コンストラクタ
        //  - _path : HTMLファイルのパスまたはURL
        //  - _ctx  : DirectXレンダリングコンテキスト
        WidgetRenderer(std::string _path, RenderContext& _ctx);

        // ウィジェットのピクセル位置を設定
        void SetPositionPx(float _x, float _y) { posPx_ = { _x, _y }; }

        // ウィジェットのサイズをピクセル単位で設定
        void SetSizePx(float w, float h);

        // ウィジェットの現在のピクセル位置を取得
        DirectX::SimpleMath::Vector2 GetPositionPx() const { return posPx_; }

        // ウィジェットの現在のサイズを取得（ピクセル単位）
        DirectX::SimpleMath::Vector2 GetSizePx() const { return sizePx_; }

        // 指定サイズの DirectX テクスチャを生成
        void CreateTexture(uint32_t w, uint32_t h);

        // RenderQueue に描画コマンドを登録
        void Submit(RenderQueue& _queue, RenderContext& _ctx) override;

        std::string NormalizeURL(const std::string& url) {
            // 小文字化してプロトコルを判定
            std::string lower = url;
            std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

            if (lower.rfind("http://", 0) == 0 || lower.rfind("https://", 0) == 0) {
                // http/https はそのまま返す
                return url;
            }
            if (lower.rfind("file://", 0) == 0) {
                // file:// がすでに絶対パスで与えられている場合はそのまま返す
                return url;
            }

            // それ以外はローカル相対パスとして絶対パスに変換して file:/// にする
            std::filesystem::path abs = std::filesystem::absolute(url);
            std::string s = abs.string();
            std::replace(s.begin(), s.end(), '\\', '/');
            return "file:///" + s;
        }

    private:
        DirectX::SimpleMath::Vector2 posPx_{ 0,0 };      // ウィジェットの左上座標 (ピクセル)
        DirectX::SimpleMath::Vector2 sizePx_{ 100,100 }; // ウィジェットのサイズ (ピクセル)

        // 全インスタンスで共有する四角形メッシュ
        static std::shared_ptr<GameObjectSystem::Resource::MeshBuffer> quad_;

        std::string htmlPath_;                           // HTMLファイルのパスまたはURL
        ultralight::RefPtr<ultralight::View> view_;      // Ultralight ビュー

        ComPtr<ID3D11Texture2D> tex_;                    // HTML内容を転送するテクスチャ
        ComPtr<ID3D11ShaderResourceView> srv_;           // ピクセルシェーダ用 SRV

        RenderContext& ctx_;                             // DirectXコンテキスト参照
    };

} // namespace GameObjectSystem::Renderer
