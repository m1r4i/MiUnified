#pragma once
#include "IScene.h"
#include "SceneFader.h"

#include <memory>
#include <string>
#include <unordered_map>

#include "../../MiUnified/Kernel/Graphics/Renderer/RenderQueue.h"
#include "../../MiUnified/Kernel/Graphics/Renderer/RenderContext.h"

using namespace GameObjectSystem;

namespace Scene {
	class SceneManager {
	public:
		// シングルトンの取得
		static SceneManager& Instance() {
			static SceneManager instance;
			return instance;
		}

		// コピー禁止・代入禁止
		SceneManager(const SceneManager&) = delete;
		SceneManager& operator=(const SceneManager&) = delete;

		/// <summary>
		/// SceneManagerの初期化処理
		/// </summary>
		void Initialize();

		/// <summary>
		/// シーンの登録
		/// </summary>
		void RegisterScene(const std::string& name, std::unique_ptr<IScene> scene);

		/// <summary>
		/// 一番最初のシーンの設定
		/// </summary>
		void SetFirstScene(const std::string& name);

		/// <summary>
		/// シーンの設定
		/// </summary>
		void SetCurrentScene(const std::string& name, SceneFader::Type fadeType, float _duration = 1.0);

		/// <summary>
		/// 現在のシーンを更新
		/// </summary>
		void Update(float deltaTime);

		/// <summary>
		/// 現在のシーンを描画
		/// </summary>
		void Render();

		const std::string& GetFirstSceneName();

	private:
		// コンストラクタ/デストラクタを private にする
		SceneManager() = default;
		~SceneManager() = default;

		// シーンのポインタ
		IScene* currentScene_ = nullptr;

		// フェード後に移行するシーン
		IScene* nextScene_ = nullptr;
		std::string nextSceneName_;

		// シーン一覧
		std::unordered_map<std::string, std::unique_ptr<IScene>> scenes_;

		// フェード管理
		SceneFader fader_;

		// レンダーコンテキスト管理
		RenderContext ctx_;
	};
}
