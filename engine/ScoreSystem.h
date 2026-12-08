#pragma once

#include <algorithm>
#include <string>

#include "Scene.h"
#include "ScoreComponent.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class ScoreSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("ScoreSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>*, SceneView<Components...>* scene) override {
        auto& entManager = scene->GetEntityManager();
        for (const auto& entity : entManager) {
            EntityID id = entity.GetID();
            if (!entManager.template HasComponent<ScoreComponent>(id)) continue;

            auto& score = entManager.template GetComponent<ScoreComponent>(id);
            int actualScore = std::clamp(score.score, 0, 999);
            int digits[3] = {(actualScore / 100) % 10, (actualScore / 10) % 10, actualScore % 10};

            for (int i = 0; i < 3; ++i) {
                EntityID id2 = score.digitID[i];
                if (!entManager.template HasComponent<SpriteComponent>(id2)) continue;
                entManager.template GetComponent<SpriteComponent>(id2).textureID =
                    score.digitTextureID[digits[i]];
            }
        }
        return kContinue;
    }
};

}
