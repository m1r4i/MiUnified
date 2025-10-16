#pragma once
#include <vector>
#include <memory>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <DirectXMath.h>

namespace GameObjectSystem {
    struct VSConstants {
        DirectX::XMMATRIX World;
        DirectX::XMMATRIX View;
        DirectX::XMMATRIX Projection;
    };

    static_assert((sizeof(VSConstants) % 16) == 0, "CB size must be 16-byte aligned");

    class Component;

    class GameObject final {
    public:
        GameObject(const std::string& _name = "GameObject")
            : name_(_name), active_(true) {
        }
        ~GameObject();

        void Update(float _deltatime);
        void Release();

        template<typename T, typename... Args>
        T* AddComponent(Args&&... _args) {
            static_assert(std::is_base_of<Component, T>::value, "T must be a Component");
            auto comp = std::make_unique<T>(std::forward<Args>(_args)...);
            comp->owner_ = this;
            T* ptr = comp.get();
            components_.push_back(std::move(comp));
            return ptr;
        }

        // コンポーネント取得
        template<typename T>
        T* GetComponent() {
            for (auto& c : components_) {
                if (auto ptr = dynamic_cast<T*>(c.get())) {
                    return ptr;
                }
            }
            return nullptr;
        }

        bool IsActive() const { return active_; }
        void SetActive(bool _active) { active_ = _active; }
        const std::string& GetName() const { return name_; }

    private:
        std::string name_;
        bool active_;
        std::vector<std::unique_ptr<Component>> components_;
    };
}