#pragma once

#include <algorithm>
#include <string>

#include "CameraComponent.h"
#include "LocationComponent.h"
#include "MathUtil.h"
#include "Scene.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
class CameraSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("CameraSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>*, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        auto& wm = scene->GetWindowManager();
        float width = wm.GetWindowBounds().width;

        for (const auto& entity : em) {
            EntityID id = entity.GetID();
            if (!em.template HasComponent<CameraComponent>(id) ||
                !em.template HasComponent<CameraFollower>(id)) continue;

            auto& cam = em.template GetComponent<CameraComponent>(id);
            EntityID targetID = em.template GetComponent<CameraFollower>(id).entityID;
            if (!em.template HasComponent<LocationComponent>(targetID)) continue;

            const auto& player = em.template GetComponent<LocationComponent>(targetID);
            float scale = cam.worldUnitsPerPixel;
            float leftHard = cam.hardExclusion.topLeft.x;
            float rightHard = leftHard + cam.hardExclusion.width;
            float leftSoft = cam.softExclusion.topLeft.x;
            float rightSoft = leftSoft + cam.softExclusion.width;

            float px = width / 2.f + (player.loc.x - cam.position.x) / scale;
            if (px < leftHard) cam.position.x -= (leftHard - px) * scale;
            else if (px > rightHard) cam.position.x += (px - rightHard) * scale;

            px = width / 2.f + (player.loc.x - cam.position.x) / scale;
            float speed = std::clamp(cam.speed, 0.f, 1.f);
            if (px < leftSoft) cam.position.x -= (leftSoft - px) * scale * speed;
            else if (px > rightSoft) cam.position.x += (px - rightSoft) * scale * speed;

            cam.position.x = std::max(cam.position.x, width * 0.5f * scale);

            Point2D center = cam.position;
            if (em.template HasComponent<CameraShake>(id)) {
                auto& shake = em.template GetComponent<CameraShake>(id);
                if (shake.frameLimit > 0) {
                    float sign = (shake.frameLimit % 2 == 0) ? 1.f : -1.f;
                    center.x += shake.offset.x * sign;
                    center.y += shake.offset.y * sign;
                    shake.offset.x *= 0.8f;
                    shake.offset.y *= 0.8f;
                    --shake.frameLimit;
                } else {
                    em.template RemoveComponent<CameraShake>(id);
                }
            }
            wm.SetWorldCenter(center);
            wm.SetWorldScale(scale);
        }
        return kContinue;
    }
};

}
