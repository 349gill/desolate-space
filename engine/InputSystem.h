#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

#include "CollisionComponent.h"
#include "CombatComponents.h"
#include "Entity.h"
#include "InputComponent.h"
#include "Keyboard.h"
#include "LocationComponent.h"
#include "Scene.h"
#include "SoundManager.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

const float kMaxRunVelocity = 15.f;
const float kDashVelocity = 50.f;
const float kJumpVelocity = 25.f;
const float kGroundRunAcceleration = 5.f;
const float kAirRunAcceleration = 4.f;
const int kDashInterval = 60;
const int kDashFrames = 10;

template <typename... Components>
class InputSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("InputSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        struct PendingShot {
            Point2D loc, vel;
            int dmg;
            bool flipX;
            SpriteID spr;
        };
        std::vector<PendingShot> shots;

        size_t count = em.Size();
        for (EntityID id = 0; id < count; ++id) {
            if (!em.template HasComponent<InputComponent>(id) ||
                !em.template HasComponent<MovementComponent>(id) ||
                !em.template HasComponent<CollisionComponent>(id)) continue;

            auto& input = em.template GetComponent<InputComponent>(id);
            auto& move = em.template GetComponent<MovementComponent>(id);
            auto& box = em.template GetComponent<CollisionComponent>(id);

            bool lP = input.keydown.test(Key::Left);
            bool rP = input.keydown.test(Key::Right);
            bool dP = input.keydown.test(Key::Down);
            bool jP = input.keydown.test(Key::Z) && !input.lastKeydown.test(Key::Z);
            bool cP = input.keydown.test(Key::C);
            bool shootP = input.keydown.test(Key::X) || input.keydown.test(Key::Space);
            bool jumpRel = !input.keydown.test(Key::Z) && input.lastKeydown.test(Key::Z);

            float accel = box.onGround ? kGroundRunAcceleration : kAirRunAcceleration;
            input.lastDash += 1;

            if (input.lastDash >= kDashFrames) {
                if (lP && !rP) move.velocity.x -= accel;
                else if (rP && !lP) move.velocity.x += accel;
                else if (move.velocity.x > 0.f) move.velocity.x = std::max(0.f, move.velocity.x - 3.f);
                else if (move.velocity.x < 0.f) move.velocity.x = std::min(0.f, move.velocity.x + 3.f);
                move.velocity.x = std::clamp(move.velocity.x, -kMaxRunVelocity, kMaxRunVelocity);
            }

            if (jP) {
                bool jumped = true;
                if (box.onGround) {
                    move.velocity.y = -kJumpVelocity;
                } else if (box.onLeftWall && lP && move.velocity.y > 0.f) {
                    move.velocity.x = kMaxRunVelocity;
                    move.velocity.y = -kJumpVelocity;
                } else if (box.onRightWall && rP && move.velocity.y > 0.f) {
                    move.velocity.x = -kMaxRunVelocity;
                    move.velocity.y = -kJumpVelocity;
                } else {
                    jumped = false;
                }
                if (jumped) engine->GetSoundManager().GetSound("jump").play();
            }

            if (jumpRel && move.velocity.y < 0.f) move.velocity.y *= 0.5f;

            if (cP && input.lastDash >= kDashInterval && lP != rP) {
                move.velocity.x = lP ? -kDashVelocity : kDashVelocity;
                move.velocity.y = 0.f;
                if (em.template HasComponent<GravityComponent>(id)) {
                    em.template GetComponent<GravityComponent>(id).disabledTimer = kDashFrames;
                }
                input.lastDash = 0;
            }

            if (dP && !box.onGround && move.velocity.y > 0.f) move.velocity.y += 1.f;

            if (em.template HasComponent<WeaponComponent>(id)) {
                auto& wep = em.template GetComponent<WeaponComponent>(id);
                if (lP && !rP) wep.facingRight = false;
                else if (rP && !lP) wep.facingRight = true;
                if (wep.cooldown > 0) --wep.cooldown;

                if (shootP && wep.cooldown == 0 && em.template HasComponent<LocationComponent>(id)) {
                    static constexpr int kRate[3] = {18, 9, 4};
                    static constexpr int kDmg[3] = {2, 2, 3};
                    static constexpr float kSpd[3] = {22.f, 28.f, 32.f};
                    static constexpr const char* kSfx[3] = {"pistol", "ar", "mg"};
                    int t = static_cast<int>(wep.tier);
                    wep.cooldown = kRate[t];

                    Point2D p = em.template GetComponent<LocationComponent>(id).loc;
                    float dir = wep.facingRight ? 1.f : -1.f;
                    Point2D bLoc(p.x + (wep.facingRight ? 68.f : -4.f), p.y + 28.f);
                    float spreadY = (t == 2) ? static_cast<float>((input.lastDash % 5) - 2) * 0.7f : 0.f;
                    shots.push_back({bLoc, {dir * kSpd[t], spreadY}, kDmg[t], !wep.facingRight, wep.bulletSprite});
                    engine->GetSoundManager().GetSound(kSfx[t]).play();
                }

                if (em.template HasComponent<SpriteComponent>(id)) {
                    auto& spr = em.template GetComponent<SpriteComponent>(id);
                    spr.flipX = !wep.facingRight;
                    if (shootP) spr.SetAnim(wep.shootFrames, 5);
                    else if (!box.onGround) spr.SetAnim(wep.jumpFrames, 10, false);
                    else if (std::abs(move.velocity.x) > 1.f) spr.SetAnim(wep.runFrames, 5);
                    else spr.SetAnim(wep.idleFrames, 18);
                }
            }

            input.lastKeydown = input.keydown;
        }

        for (const auto& s : shots) {
            EntityID b = em.CreateEntity("bullet");
            em.AddComponent(b, LocationComponent{s.loc});
            em.AddComponent(b, MovementComponent{s.vel});
            CollisionComponent bc{};
            bc.collisionBox = {{0.f, 0.f}, 16.f, 6.f};
            bc.previousCollisionBox = {s.loc, 16.f, 6.f};
            em.AddComponent(b, bc);
            SpriteComponent bs(s.spr, {{0.f, 0.f}, 16.f, 6.f}, true, 2);
            bs.flipX = s.flipX;
            em.AddComponent(b, bs);
            em.AddComponent(b, ProjectileComponent{true, s.dmg, 75});
        }
        return kContinue;
    }
};

}
