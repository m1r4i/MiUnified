#include "SceneFader.h"
#include <algorithm> // std::clamp
#include <iostream>  // デバッグ出力用（本来は描画APIに置き換える）
#include <string>

#include "../Logger/DebugLog.h"

namespace Scene {
    SceneFader::SceneFader()
        : type_(Type::NONE), duration_(0.0f), timer_(0.0f), active_(false) {}

    void SceneFader::Start(Type type, float duration) {
        type_ = type;
        duration_ = duration;
        timer_ = 0.0f;
        active_ = (type != Type::NONE);

		if (active_) {
            std::string fadeTypeStr = (type_ == Type::FADE_IN) ? "FADE_IN" : "FADE_OUT";
            DBG_DEBUG("SceneFader started: " + fadeTypeStr + ", Duration=" + std::to_string(duration_));
		}
    }

    bool SceneFader::IsActive() const {
        return active_;
    }

    float SceneFader::GetProgress() const {
        if (!active_ || duration_ <= 0.0f) return 0.0f;
        return std::clamp(timer_ / duration_, 0.0f, 1.0f);
    }

    void SceneFader::Update(float deltaTime) {
        if (!active_) return;
        timer_ += deltaTime;

        if (timer_ >= duration_) {
            timer_ = duration_;
            active_ = false; // 終了
        }
    }

    void SceneFader::Render() {
        if (!active_) return;

        float alpha = GetProgress();
        
    }
}
