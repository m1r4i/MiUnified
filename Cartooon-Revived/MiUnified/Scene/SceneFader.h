#pragma once
namespace Scene {
    class SceneFader {
    public:
        enum class Type {
            NONE,
            FADE_OUT,
            FADE_IN
        };

        SceneFader();

        void Start(Type type, float duration);
        bool IsActive() const;
        float GetProgress() const;

        void Update(float deltaTime);
        void Render();

    private:
        Type type_ = Type::NONE;
        float duration_ = 0;
        float timer_ = 0;
        bool active_ = false;
    };
}
