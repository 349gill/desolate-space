#pragma once

#include <functional>
#include "Scene.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class OverlayMenuSystem : public System<Components...> {
public:
    using Action = std::function<void(EngineView<Components...>*)>;
    OverlayMenuSystem(Action onConfirm, Action onBack)
        : mOnConfirm(std::move(onConfirm)), mOnBack(std::move(onBack)) {}

    const std::string& GetName() const override {
        static std::string name("OverlayMenuSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>*) override {
        if (mDelay > 0) {
            --mDelay;
            return kContinue;
        }
        for (const sf::Event& ev : engine->GetFrameEvents()) {
            const auto* kp = ev.getIf<sf::Event::KeyPressed>();
            if (!kp) continue;
            if (kp->scancode == sf::Keyboard::Scancode::Enter && mOnConfirm) {
                mOnConfirm(engine);
                return kContinue;
            }
            if ((kp->scancode == sf::Keyboard::Scancode::Escape ||
                 kp->scancode == sf::Keyboard::Scancode::P ||
                 kp->scancode == sf::Keyboard::Scancode::Q) && mOnBack) {
                mOnBack(engine);
                return kContinue;
            }
        }
        return kContinue;
    }

private:
    Action mOnConfirm;
    Action mOnBack;
    int mDelay = 18;
};

}
