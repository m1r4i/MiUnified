#include "../../MiUnified/GameObject/Components/Component.h"
#include "../../MiUnified//GameObject/GameObject.h"

using namespace GameObjectSystem;

using namespace GameObjectSystem;

GameObject::~GameObject() {
    Release();
}

void GameObject::Update(float _deltaTime) {
    for (auto& comp : components_) {
        if (comp) comp->Update(_deltaTime);
    }
}

void GameObject::Release() {
    components_.clear();
}