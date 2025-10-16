#pragma once
#include "../GameObject.h"

namespace GameObjectSystem {
class Component {
    friend class GameObject;
    public:
       Component() { Init(); };
       virtual ~Component() { Release(); };
       virtual void Init() {}
       virtual void Update(float _deltaTime) {}
       virtual void Release() {}
    protected:
        GameObject* owner_ = nullptr; // èäëÆÇ∑ÇÈGameObject
    };
}