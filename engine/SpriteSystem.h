#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "LocationComponent.h"
#include "Scene.h"
#include "SpriteComponent.h"
#include "SystemManager.h"
#include <SFML/Graphics/VertexArray.hpp>

namespace ECSEngine {

template <typename... Components>
class SpriteSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("SpriteSystem");
        return name;
    }

    bool IsRenderSystem() const override { return true; }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        auto& sm = scene->GetSpriteManager();
        auto& wm = scene->GetWindowManager();
        auto& shm = scene->GetShaderManager();
        auto window = wm.GetWindow();
        Rect winBounds = wm.GetWindowBounds();
        Point2D camCenter = wm.GetWorldCenter();

        struct DrawItem {
            int layer;
            const std::string* shader;
            EntityID id;
        };
        std::vector<DrawItem> items;
        items.reserve(em.Size());

        for (const Entity& e : em) {
            EntityID id = e.GetID();
            if (!em.template HasComponent<SpriteComponent>(id)) 
                continue;

            const auto& sc = em.template GetComponent<SpriteComponent>(id);

            if (sc.worldSpace && !sc.tileHorizontal && !em.template HasComponent<LocationComponent>(id)) {
                continue;
            }
            items.push_back({sc.layer, &sc.shaderName, id});
        }

        std::sort(items.begin(), items.end(), [](const DrawItem& a, const DrawItem& b) {
            if (a.layer != b.layer) return a.layer < b.layer;
            return *a.shader < *b.shader;
        });

        sf::VertexArray batch(sf::PrimitiveType::Triangles);
        auto flush = [&](const std::string& shaderName) {
            if (batch.getVertexCount() == 0) return;
            sf::RenderStates states;
            states.texture = &sm.GetTexture();
            if (sf::Shader* sh = shm.GetShader(shaderName)) {
                sh->setUniform("u_time", engine->GetElapsedTime());
                states.shader = sh;
            }
            window->draw(batch, states);
            batch.clear();
        };

        // Edited by AI
        auto emitQuad = [&](float x0, float y0, float x1, float y1, sf::IntRect tr,
                            bool flipX, bool rotate90, sf::Color col) {
            float u0 = static_cast<float>(tr.position.x);
            float v0 = static_cast<float>(tr.position.y);
            float u1 = u0 + static_cast<float>(tr.size.x);
            float v1 = v0 + static_cast<float>(tr.size.y);

            if (flipX) 
                std::swap(u0, u1);

            sf::Vector2f t0{u0, v0}, t1{u1, v0}, t2{u1, v1}, t3{u0, v1};
            if (rotate90) {
                t0 = {u0, v1};
                t1 = {u0, v0};
                t2 = {u1, v0};
                t3 = {u1, v1};
            }
            batch.append(sf::Vertex{{x0, y0}, col, t0});
            batch.append(sf::Vertex{{x1, y0}, col, t1});
            batch.append(sf::Vertex{{x1, y1}, col, t2});
            batch.append(sf::Vertex{{x0, y0}, col, t0});
            batch.append(sf::Vertex{{x1, y1}, col, t2});
            batch.append(sf::Vertex{{x0, y1}, col, t3});
        };

        int curLayer = 0;
        std::string curShader;
        bool started = false;

        for (const auto& item : items) {
            if (started && (item.layer != curLayer || *item.shader != curShader)) {
                flush(curShader);
            }
            curLayer = item.layer;
            curShader = *item.shader;
            started = true;

            const auto& sc = em.template GetComponent<SpriteComponent>(item.id);
            sf::IntRect tr = sm.GetRect(sc.textureID);

            // Edited by AI
            if (sc.tileHorizontal) {
                float h = sc.bounds.height;
                float w = sc.bounds.width;
                if (w <= 0.f && tr.size.y > 0) {
                    w = h * (static_cast<float>(tr.size.x) / static_cast<float>(tr.size.y));
                }
                if (w <= 1.f) continue;
                float scroll = std::fmod(camCenter.x * sc.parallax, w);
                if (scroll < 0.f) scroll += w;
                for (float x = -scroll; x < winBounds.width; x += w) {
                    emitQuad(x, sc.bounds.topLeft.y, x + w, sc.bounds.topLeft.y + h, tr, sc.flipX, false, sc.tint);
                }
                continue;
            }

            Rect b = sc.bounds;
            if (em.template HasComponent<LocationComponent>(item.id)) {
                const Point2D& loc = em.template GetComponent<LocationComponent>(item.id).loc;
                b.topLeft.x += loc.x;
                b.topLeft.y += loc.y;
            }
            if (sc.worldSpace) {
                b.topLeft.x += camCenter.x * (1.f - sc.parallax);
                b = wm.WorldToWindow(b);
                if (b.topLeft.x + b.width < 0.f || b.topLeft.x > winBounds.width ||
                    b.topLeft.y + b.height < 0.f || b.topLeft.y > winBounds.height) {
                    continue;
                }
            }
            emitQuad(b.topLeft.x, b.topLeft.y, b.topLeft.x + b.width, b.topLeft.y + b.height, tr, sc.flipX, sc.rotate90, sc.tint); // Edited by AI
        }
        if (started) flush(curShader);
        return kContinue;
    }
};
}
