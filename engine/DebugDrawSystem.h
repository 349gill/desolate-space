#pragma once

#include "CollisionComponent.h"
#include "LocationComponent.h"
#include "Scene.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class DebugDrawSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("DebugDrawSystem");
        return name;
    }
    bool IsRenderSystem() const override { return true; }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        if (!engine->IsDebug()) return kContinue;
        auto& em = scene->GetEntityManager();
        auto& wm = scene->GetWindowManager();
        for (const auto& entity : em) {
            EntityID id = entity.GetID();
            if (!em.template HasComponent<LocationComponent>(id) ||
                !em.template HasComponent<CollisionComponent>(id)) continue;
            const Point2D& loc = em.template GetComponent<LocationComponent>(id).loc;
            const Rect& box = em.template GetComponent<CollisionComponent>(id).collisionBox;
            wm.DebugFrameRect({{loc.x + box.topLeft.x, loc.y + box.topLeft.y}, box.width, box.height}, 255, 0, 0);
        }
        return kContinue;
    }
};

}