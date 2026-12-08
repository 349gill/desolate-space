#pragma once

#include <functional>
#include "InputComponent.h"
#include "Scene.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class ProcessEventsSystem : public System<Components...> {
public:
    using PauseCallback = std::function<void(EngineView<Components...>*)>;
    explicit ProcessEventsSystem(PauseCallback onPause = nullptr) : mOnPause(std::move(onPause)) {}

    const std::string& GetName() const override {
        static std::string name("ProcessEventsSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        for (const sf::Event& ev : engine->GetFrameEvents()) {
            const auto* pressed = ev.getIf<sf::Event::KeyPressed>();
            const auto* released = ev.getIf<sf::Event::KeyReleased>();
            if (!pressed && !released) continue;

            sf::Keyboard::Scancode code = pressed ? pressed->scancode : released->scancode;
            if (code == sf::Keyboard::Scancode::Unknown) continue;
            bool down = (pressed != nullptr);

            if (down && mOnPause &&
                (code == sf::Keyboard::Scancode::Escape || code == sf::Keyboard::Scancode::P)) {
                for (const auto& entity : em) {
                    EntityID id = entity.GetID();
                    if (em.template HasComponent<InputComponent>(id)) {
                        em.template GetComponent<InputComponent>(id).keydown.reset();
                    }
                }
                mOnPause(engine);
                return kContinue;
            }
            for (const auto& entity : em) {
                EntityID id = entity.GetID();
                if (!em.template HasComponent<InputComponent>(id)) continue;
                em.template GetComponent<InputComponent>(id).keydown[static_cast<size_t>(code)] = down;
            }
        }
        return kContinue;
    }

private:
    PauseCallback mOnPause;
};

}
