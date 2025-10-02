# ちゃんと設計思想を残しておこう
```
DDevice … 物理GPUとSwapChain管理（既存）
├─ RenderTarget … 低レベルRT（既存）
├─ ViewportProfile … 低レベルViewport/Scissor（既存）
├─ RenderProfile … 低レベル描画プロファイル（RT+VP+Pipeline）
├─ RenderProfileManager … 複数RenderProfile管理（既存）
└─ SceneView（抽象化レイヤ）
    ├─ Camera（視点）
    ├─ RenderPipeline（どのシェーダ/パスを使うか）
    └─ RenderProfile（どこに描くか）
```

# Tobe
```
Window window(...);

// 初期化
GraphicSettings initial;
initial.SetResolution(1920, 1080);
initial.SetVSync(true);

GraphicsSystem graphics(window, GPUTools::GPU_SELECT_MODE::AUTO, initial);

// 設定変更
auto settings = graphics.GetSettings();
settings.SetResolution(2560, 1440);
settings.SetFullscreen(true);
graphics.ApplySettings(settings);

// ミニマップビュー追加
auto& viewManager = graphics.GetSceneViewManager();
viewManager.AddView(minimapDesc);

// ポストプロセス追加
graphics.AddPostProcessEffect("Bloom", bloomPipeline);
graphics.AddPostProcessEffect("ToneMapping", tonemapPipeline);

// ゲームループ
while (running) {
    graphics.BeginFrame();

    graphics.RenderScene();       // 全SceneView描画
    graphics.RenderPostProcess(); // Bloom, ToneMappingなど実行

    graphics.EndFrame();
}
```

# 現状  
RenderTargetを切り離した。  
これを管理するためのManagerを作成しなければならない。  

# Sceneについて考える
```

```