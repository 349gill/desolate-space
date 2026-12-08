#pragma once

#include "Scene.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class AnimationSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("AnimationSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>*, SceneView<Components...>* scene) override {
        auto& storage = scene->GetEntityManager().template GetComponentStorage<SpriteComponent>();
        for (size_t i = 0; i < storage.mStorage.size(); ++i) {
            if (!storage.mValid[i]) continue;
            auto& s = storage.mStorage[i];
            if (s.frames.size() <= 1) continue;
            if (++s.frameTimer >= s.frameDelay) {
                s.frameTimer = 0;
                if (s.currentFrame + 1 < s.frames.size()) {
                    ++s.currentFrame;
                } else if (s.loop) {
                    s.currentFrame = 0;
                }
                s.textureID = s.frames[s.currentFrame];
            }
        }
        return kContinue;
    }
};

}
