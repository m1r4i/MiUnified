#include "../../MiUnified/GameObject/Components/Component.h"
#include "../../MiUnified//GameObject/GameObject.h"

using namespace GameObjectSystem;

using namespace GameObjectSystem;

GameObject::~GameObject() {
    Release();
}

void GameObject::Update(float deltaTime) {
    for (auto& comp : components_) {
        if (comp) comp->Update();
    }
}

void GameObject::Release() {
    components_.clear();
}