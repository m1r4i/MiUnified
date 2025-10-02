#include "../Logger/DebugLog.h"
#include "SceneManager.h"
#include <iostream>


namespace Scene {
    void SceneManager::Initialize() {
        currentScene_ = nullptr;
        nextScene_ = nullptr;
        nextSceneName_.clear();

        DBG_INFO("SceneManager Initialized");
    }

    void SceneManager::RegisterScene(const std::string& name, std::unique_ptr<IScene> scene) {
        scenes_[name] = std::move(scene);
		DBG_INFO("Scene [" + name + "] registered.");
    }

	void SceneManager::SetFirstScene(const std::string& name) {
		auto it = scenes_.find(name);
		if (it == scenes_.end()) {
			DBG_ERROR("Scene [" + name + "] not found!");
			return;
		}

		currentScene_ = it->second.get();
		nextScene_ = nullptr;
		nextSceneName_ = name;
		DBG_INFO("First scene set to [" + name + "]");
	}

    void SceneManager::SetCurrentScene(const std::string& name, SceneFader::Type fadeType, float _duration) {
        auto it = scenes_.find(name);
        if (it == scenes_.end()) {
            DBG_ERROR("Scene [" + name + "] not found!");
            return;
        }

        if (fadeType == SceneFader::Type::NONE) {
            // 即切り替え
            currentScene_ = it->second.get();
            nextScene_ = nullptr;
            nextSceneName_ = name;
            DBG_INFO("Scene instantly changed to [" + name + "]");

            if (currentScene_) {
                currentScene_->OnEnter();
            }
        }
        else {
            // フェードあり切り替え
            fader_.Start(fadeType, _duration);
            nextScene_ = it->second.get();
            nextSceneName_ = name;
            DBG_INFO("Scene [" + name + "] set to change after fade.");
        }
    }


    void SceneManager::Update(float deltaTime) {
        // フェード更新
        fader_.Update(deltaTime);

        // フェードアウト完了したらシーン切り替え
        if (!fader_.IsActive() && nextScene_) {
            currentScene_ = nextScene_;
            nextScene_ = nullptr;
			DBG_INFO("Scene changed to [" + nextSceneName_ + "]");

            if (currentScene_) {
                currentScene_->OnEnter();
            }
        }

        if (currentScene_) {
            currentScene_->Update(deltaTime);
        }
    }

    void SceneManager::Render() {
        if (currentScene_) {
            currentScene_->Render();
        }

        // フェード描画
        fader_.Render();
    }

	const std::string& SceneManager::GetFirstSceneName() {
		return nextSceneName_;
	}
}
