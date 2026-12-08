#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

#include "CameraComponent.h"
#include "CollisionComponent.h"
#include "CombatComponents.h"
#include "InputComponent.h"
#include "LocationComponent.h"
#include "Scene.h"
#include "ScoreComponent.h"
#include "SpriteComponent.h"
#include "SystemManager.h"

namespace ECSEngine {

template <typename... Components>
inline void TriggerShake(EntityManager<Components...>& em, float ox, float oy, int frames) {
    for (const auto& e : em) {
        if (em.template HasComponent<CameraComponent>(e.GetID())) {
            em.AddComponent(e.GetID(), CameraShake{frames, {ox, oy}});
            return;
        }
    }
}

template <typename... Components>
class EnemyAISystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("EnemyAISystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        Point2D playerPos{};
        bool hasPlayer = false;
        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (em.template HasComponent<InputComponent>(id) &&
                em.template HasComponent<LocationComponent>(id)) {
                playerPos = em.template GetComponent<LocationComponent>(id).loc;
                hasPlayer = true;
                break;
            }
        }
        if (!hasPlayer) return kContinue;

        struct PendingBullet {
            Point2D loc, vel;
            SpriteID spr;
        };
        std::vector<PendingBullet> bullets;

        size_t count = em.Size();
        for (EntityID id = 0; id < count; ++id) {
            if (!em.template HasComponent<EnemyComponent>(id) ||
                !em.template HasComponent<LocationComponent>(id) ||
                !em.template HasComponent<MovementComponent>(id)) continue;

            auto& ai = em.template GetComponent<EnemyComponent>(id);
            const auto& loc = em.template GetComponent<LocationComponent>(id).loc;
            auto& vel = em.template GetComponent<MovementComponent>(id).velocity;
            float dx = playerPos.x - loc.x;
            float dy = playerPos.y - loc.y;
            float dist = std::hypot(dx, dy);

            if (em.template HasComponent<SpriteComponent>(id)) {
                em.template GetComponent<SpriteComponent>(id).flipX = (dx < 0.f);
            }

            if (ai.kind == EnemyKind::kPatrol || ai.kind == EnemyKind::kBossWalker) {
                float spd = (ai.kind == EnemyKind::kBossWalker) ? 3.5f : 2.5f;
                if (vel.x == 0.f) vel.x = spd;
                if (em.template HasComponent<CollisionComponent>(id)) {
                    const auto& col = em.template GetComponent<CollisionComponent>(id);
                    if (col.onRightWall) vel.x = -spd;
                    else if (col.onLeftWall) vel.x = spd;
                }
                if (loc.x > ai.homeX + ai.patrolRange) vel.x = -spd;
                if (loc.x < ai.homeX - ai.patrolRange) vel.x = spd;
            } else if (ai.kind == EnemyKind::kBossCommand) {
                vel.x = (dist < 800.f) ? std::clamp(dx * 0.015f, -3.5f, 3.5f) : 0.f;
            }

            if (ai.kind != EnemyKind::kPatrol && dist < 740.f) {
                if (--ai.fireTimer <= 0) {
                    bool enraged = (ai.kind == EnemyKind::kBossCommand) &&
                                   em.template HasComponent<HealthComponent>(id) &&
                                   em.template GetComponent<HealthComponent>(id).hp <= 55;
                    ai.fireTimer = (ai.kind == EnemyKind::kBlaster) ? 88 : (enraged ? 44 : 62);
                    int shots = enraged ? 5 : (ai.kind == EnemyKind::kBossTurret ? 3 : 1);
                    float baseAng = std::atan2(dy, dx);
                    for (int s = 0; s < shots; ++s) {
                        float ang = baseAng + static_cast<float>(s - shots / 2) * 0.16f;
                        bullets.push_back({{loc.x + 24.f, loc.y + 24.f},
                                           {std::cos(ang) * 10.f, std::sin(ang) * 10.f},
                                           ai.bulletSprite});
                    }
                    engine->GetSoundManager().GetSound("mg").play();
                }
            }
        }

        for (const auto& b : bullets) {
            EntityID eid = em.CreateEntity("ebullet");
            em.AddComponent(eid, LocationComponent{b.loc});
            em.AddComponent(eid, MovementComponent{b.vel});
            CollisionComponent bc{};
            bc.collisionBox = {{0.f, 0.f}, 18.f, 18.f};
            bc.previousCollisionBox = {b.loc, 18.f, 18.f};
            em.AddComponent(eid, bc);
            em.AddComponent(eid, SpriteComponent{b.spr, {{0.f, 0.f}, 22.f, 22.f}, true, 2});
            em.AddComponent(eid, ProjectileComponent{false, 1, 110});
        }
        return kContinue;
    }
};

template <typename... Components>
class GameStatusSystem : public System<Components...> {
public:
    const std::string& GetName() const override {
        static std::string name("GameStatusSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        int playerHp = 0;
        int playerStreak = 0;
        WeaponTier playerTier = WeaponTier::kPistol;

        std::vector<Point2D> enemyTargets;
        std::vector<EntityID> readyShips;

        size_t count = em.Size();
        for (EntityID id = 0; id < count; ++id) {
            if (!em.IsValid(id)) continue;
            if (em.template HasComponent<ParticleComponent>(id)) {
                if (--em.template GetComponent<ParticleComponent>(id).lifetime <= 0) {
                    em.RemoveEntity(id);
                    continue;
                }
            }
            if (em.template HasComponent<ProjectileComponent>(id)) {
                if (--em.template GetComponent<ProjectileComponent>(id).lifetime <= 0) {
                    em.RemoveEntity(id);
                    continue;
                }
            }
            if (em.template HasComponent<EnemyComponent>(id) &&
                em.template HasComponent<LocationComponent>(id)) {
                Point2D el = em.template GetComponent<LocationComponent>(id).loc;
                if (em.template HasComponent<CollisionComponent>(id)) {
                    const auto& cb = em.template GetComponent<CollisionComponent>(id).collisionBox;
                    el.x += cb.topLeft.x + cb.width * 0.5f;
                    el.y += cb.topLeft.y + cb.height * 0.5f;
                }
                enemyTargets.push_back(el);
            }
            if (em.template HasComponent<AirstrikeComponent>(id)) {
                auto& air = em.template GetComponent<AirstrikeComponent>(id);
                if (--air.lifetime <= 0) {
                    em.RemoveEntity(id);
                    continue;
                }
                if (--air.bombTimer <= 0 && em.template HasComponent<LocationComponent>(id)) {
                    readyShips.push_back(id);
                }
            }
            if (em.template HasComponent<HealthComponent>(id)) {
                auto& h = em.template GetComponent<HealthComponent>(id);
                if (h.invulnTimer > 0) --h.invulnTimer;
                if (h.hitFlashTimer > 0) {
                    if (--h.hitFlashTimer == 0 && em.template HasComponent<SpriteComponent>(id)) {
                        em.template GetComponent<SpriteComponent>(id).shaderName.clear();
                    }
                }
                if (em.template HasComponent<InputComponent>(id)) {
                    playerHp = h.hp;
                }
            }
            if (em.template HasComponent<InputComponent>(id) &&
                em.template HasComponent<WeaponComponent>(id)) {
                const auto& w = em.template GetComponent<WeaponComponent>(id);
                playerTier = w.tier;
                playerStreak = w.killStreak;
            }
        }

        struct PendingBomb {
            Point2D loc, vel;
            SpriteID spr;
        };
        std::vector<PendingBomb> bombs;

        for (EntityID sid : readyShips) {
            auto& air = em.template GetComponent<AirstrikeComponent>(sid);
            Point2D p = em.template GetComponent<LocationComponent>(sid).loc;
            Point2D origin(p.x + 34.f, p.y + 34.f);

            bool found = false;
            Point2D best{};
            float bestDist = 780.f;
            for (const auto& t : enemyTargets) {
                float d = std::hypot(t.x - origin.x, t.y - origin.y);
                if (d < bestDist) {
                    bestDist = d;
                    best = t;
                    found = true;
                }
            }
            if (found) {
                air.bombTimer = 20;
                float dx = best.x - origin.x;
                float dy = best.y - origin.y;
                float inv = 18.f / std::max(bestDist, 1.f);
                bombs.push_back({origin, {dx * inv, dy * inv}, air.bombSprite});
            } else {
                air.bombTimer = 5;
            }
        }

        if (!bombs.empty()) {
            engine->GetSoundManager().GetSound("ar").play();
        }
        for (const auto& b : bombs) {
            EntityID eid = em.CreateEntity("abomb");
            em.AddComponent(eid, LocationComponent{b.loc});
            em.AddComponent(eid, MovementComponent{b.vel});
            CollisionComponent bc{};
            bc.collisionBox = {{0.f, 0.f}, 24.f, 24.f};
            bc.previousCollisionBox = {b.loc, 24.f, 24.f};
            em.AddComponent(eid, bc);
            SpriteComponent bs(b.spr, {{0.f, 0.f}, 26.f, 26.f}, true, 2);
            bs.tint = sf::Color(255, 195, 70);
            em.AddComponent(eid, bs);
            em.AddComponent(eid, ProjectileComponent{true, 6, 80, 110.f, true});
        }

        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.template HasComponent<HudBarComponent>(id) ||
                !em.template HasComponent<SpriteComponent>(id)) continue;
            int type = em.template GetComponent<HudBarComponent>(id).barType;
            auto& spr = em.template GetComponent<SpriteComponent>(id);
            if (type == 0) {
                spr.bounds.width = static_cast<float>(std::max(0, playerHp)) * 16.f;
                spr.tint = (playerHp > 6) ? sf::Color(70, 220, 110)
                         : (playerHp > 3) ? sf::Color(240, 200, 50)
                                          : sf::Color(235, 65, 65);
            } else if (type == 1) {
                spr.bounds.width = static_cast<float>(static_cast<int>(playerTier) + 1) * 53.33f;
                spr.tint = (playerTier == WeaponTier::kPistol) ? sf::Color(100, 190, 255)
                         : (playerTier == WeaponTier::kAR)     ? sf::Color(90, 235, 130)
                                                               : sf::Color(255, 205, 60);
            } else {
                spr.bounds.width = static_cast<float>(std::clamp(playerStreak, 0, 5)) * 32.f;
                spr.tint = sf::Color(255, 125, 45);
            }
        }
        return kContinue;
    }
};

template <typename... Components>
class CombatCollisionSystem : public System<Components...> {
public:
    using EndCallback = std::function<void(EngineView<Components...>*, bool won)>;
    CombatCollisionSystem(SpriteID pxSprite, std::vector<SpriteID> shipSprites,
                          SpriteID bombSprite, EndCallback onEnd)
        : mPxSprite(pxSprite), mShipSprites(std::move(shipSprites)),
          mBombSprite(bombSprite), mOnEnd(std::move(onEnd)) {}

    const std::string& GetName() const override {
        static std::string name("CombatCollisionSystem");
        return name;
    }

    tSystemReturn Run(EngineView<Components...>* engine, SceneView<Components...>* scene) override {
        auto& em = scene->GetEntityManager();
        std::vector<PendingBurst> bursts;
        std::vector<PendingPickup> pickups;
        bool triggeredEnd = false;
        bool endWon = false;
        int playerGunKills = 0;

        size_t count = em.Size();
        for (EntityID id = 0; id < count; ++id) {
            if (!em.template HasComponent<CollisionComponent>(id) ||
                !em.template HasComponent<LocationComponent>(id) ||
                !em.template HasComponent<MovementComponent>(id)) continue;

            auto& boxA = em.template GetComponent<CollisionComponent>(id);
            if (boxA.staticEntity) continue;

            bool isPlayer = em.template HasComponent<InputComponent>(id);
            bool isProj = em.template HasComponent<ProjectileComponent>(id);
            bool wasOnGround = boxA.onGround;
            boxA.onCeiling = boxA.onGround = boxA.onLeftWall = boxA.onRightWall = 0;

            auto& locA = em.template GetComponent<LocationComponent>(id);
            auto& moveA = em.template GetComponent<MovementComponent>(id);
            float rest = (isPlayer || em.template HasComponent<EnemyComponent>(id)) ? 0.f : -0.8f;

            if (isPlayer && locA.loc.y > 900.f) {
                if (DamagePlayer(engine, em, id, 2)) {
                    triggeredEnd = true;
                    endWon = false;
                    break;
                }
                if (em.template HasComponent<RespawnComponent>(id)) {
                    locA.loc = em.template GetComponent<RespawnComponent>(id).loc;
                    moveA.velocity = {0.f, 0.f};
                }
                continue;
            }

            for (EntityID id2 = 0; id2 < count; ++id2) {
                if (id == id2 || !em.IsValid(id) || !em.IsValid(id2)) continue;
                if (!em.template HasComponent<CollisionComponent>(id2) ||
                    !em.template HasComponent<LocationComponent>(id2)) continue;

                const auto& locB = em.template GetComponent<LocationComponent>(id2);
                if (std::abs(locA.loc.x - locB.loc.x) > 240.f ||
                    std::abs(locA.loc.y - locB.loc.y) > 240.f) continue;

                Rect rA = WorldBox(em, id);
                Rect rB = WorldBox(em, id2);
                if (!Overlaps(rA, rB)) continue;

                auto& boxB = em.template GetComponent<CollisionComponent>(id2);

                if (isProj) {
                    const auto proj = em.template GetComponent<ProjectileComponent>(id);
                    if (boxB.staticEntity) {
                        if (proj.splashRadius > 0.f) {
                            SplashDamage(engine, em, count, locA.loc, proj.splashRadius, proj.damage,
                                         bursts, pickups);
                        } else {
                            bursts.push_back({locA.loc, sf::Color(255, 190, 90), 5});
                        }
                        em.RemoveEntity(id);
                        break;
                    }
                    if (proj.fromPlayer && em.template HasComponent<EnemyComponent>(id2)) {
                        if (proj.splashRadius > 0.f) {
                            SplashDamage(engine, em, count, locA.loc, proj.splashRadius, proj.damage,
                                         bursts, pickups);
                        } else {
                            if (DamageEnemy(engine, em, id2, proj.damage, bursts, pickups) && !proj.isAirstrike) {
                                ++playerGunKills;
                            }
                        }
                        em.RemoveEntity(id);
                        break;
                    }
                    if (!proj.fromPlayer && em.template HasComponent<InputComponent>(id2)) {
                        if (DamagePlayer(engine, em, id2, proj.damage)) {
                            triggeredEnd = true;
                            endWon = false;
                        }
                        em.RemoveEntity(id);
                        break;
                    }
                    continue;
                }

                if (isPlayer && boxB.doesDamage) {
                    if (DamagePlayer(engine, em, id, 2)) {
                        triggeredEnd = true;
                        endWon = false;
                        break;
                    }
                    moveA.velocity.y = -18.f;
                    break;
                }

                if (boxB.staticEntity) {
                    float overX = std::min(rA.topLeft.x + rA.width, rB.topLeft.x + rB.width) -
                                  std::max(rA.topLeft.x, rB.topLeft.x);
                    float overY = std::min(rA.topLeft.y + rA.height, rB.topLeft.y + rB.height) -
                                  std::max(rA.topLeft.y, rB.topLeft.y);
                    const Rect& pA = boxA.previousCollisionBox;
                    bool horiz = (pA.topLeft.y < rB.topLeft.y + rB.height &&
                                  pA.topLeft.y + pA.height > rB.topLeft.y);
                    if (horiz) {
                        bool right = (pA.topLeft.x < rB.topLeft.x);
                        float impact = std::abs(moveA.velocity.x);
                        locA.loc.x += right ? -overX : overX;
                        moveA.velocity.x *= rest;
                        if (right) boxA.onRightWall = 1; else boxA.onLeftWall = 1;
                        if (isPlayer && impact > 10.f) {
                            TriggerShake(em, std::min(impact * 0.4f, 14.f), 0.f, 6);
                        }
                    } else {
                        bool downHit = (pA.topLeft.y < rB.topLeft.y);
                        float impact = std::abs(moveA.velocity.y);
                        locA.loc.y += downHit ? -overY : overY;
                        moveA.velocity.y *= rest;
                        if (downHit) {
                            boxA.onGround = 1;
                            if (isPlayer && !wasOnGround) {
                                engine->GetSoundManager().GetSound("land").play();
                                if (impact > 8.f) TriggerShake(em, 0.f, std::min(impact * 0.35f, 12.f), 6);
                            }
                        } else {
                            boxA.onCeiling = 1;
                            if (isPlayer && impact > 8.f) TriggerShake(em, 0.f, std::min(impact * 0.3f, 10.f), 5);
                        }
                    }
                    continue;
                }

                if (isPlayer) {
                    if (em.template HasComponent<EnemyComponent>(id2)) {
                        if (DamagePlayer(engine, em, id, 1)) {
                            triggeredEnd = true;
                            endWon = false;
                            break;
                        }
                    } else if (em.template HasComponent<PickupComponent>(id2)) {
                        auto tier = em.template GetComponent<PickupComponent>(id2).weapon;
                        if (em.template HasComponent<WeaponComponent>(id)) {
                            auto& w = em.template GetComponent<WeaponComponent>(id);
                            if (tier > w.tier) w.tier = tier;
                        }
                        if (em.template HasComponent<HealthComponent>(id)) {
                            auto& h = em.template GetComponent<HealthComponent>(id);
                            h.hp = h.maxHp;
                        }
                        if (em.template HasComponent<RespawnComponent>(id)) {
                            em.template GetComponent<RespawnComponent>(id).loc = {locB.loc.x, locB.loc.y - 40.f};
                        }
                        em.RemoveEntity(id2);
                        engine->GetSoundManager().GetSound("pickup").play();
                        AddScore(em, 40);
                    } else if (em.template HasComponent<RescueComponent>(id2)) {
                        triggeredEnd = true;
                        endWon = true;
                        break;
                    } else if (!em.template HasComponent<ProjectileComponent>(id2)) {
                        em.RemoveEntity(id2);
                        engine->GetSoundManager().GetSound("star").play();
                        AddScore(em, 5);
                    }
                }
            }
            if (triggeredEnd) break;
        }

        if (playerGunKills > 0 && !triggeredEnd) {
            bool callStrike = false;
            for (const auto& e : em) {
                EntityID pid = e.GetID();
                if (em.template HasComponent<InputComponent>(pid) &&
                    em.template HasComponent<WeaponComponent>(pid)) {
                    auto& w = em.template GetComponent<WeaponComponent>(pid);
                    w.killStreak += playerGunKills;
                    if (w.killStreak >= 5) {
                        w.killStreak = 0;
                        callStrike = true;
                    }
                    break;
                }
            }
            if (callStrike && !mShipSprites.empty()) {
                float camX = scene->GetWindowManager().GetWorldCenter().x;
                for (size_t i = 0; i < 3; ++i) {
                    EntityID ship = em.CreateEntity("airstrike");
                    Point2D sLoc(camX - 620.f - static_cast<float>(i) * 90.f,
                                 95.f + static_cast<float>(i) * 75.f);
                    em.AddComponent(ship, LocationComponent{sLoc});
                    em.AddComponent(ship, MovementComponent{18.f, 0.f});
                    SpriteID sid = mShipSprites[i % mShipSprites.size()];
                    SpriteComponent airSpr(sid, {{0.f, 0.f}, 68.f, 68.f}, true, 3);
                    airSpr.rotate90 = true;
                    em.AddComponent(ship, airSpr);
                    em.AddComponent(ship, AirstrikeComponent{105, 8 + static_cast<int>(i) * 6, mBombSprite});
                }
                engine->GetSoundManager().GetSound("pickup").play();
                TriggerShake(em, 5.f, 5.f, 10);
            }
        }

        for (const auto& b : bursts) {
            for (int i = 0; i < b.count; ++i) {
                float ang = static_cast<float>(i) * (6.28318f / static_cast<float>(b.count));
                float spd = 3.f + static_cast<float>((i * 7) % 6);
                EntityID p = em.CreateEntity("particle");
                em.AddComponent(p, LocationComponent{b.loc});
                em.AddComponent(p, MovementComponent{std::cos(ang) * spd, std::sin(ang) * spd});
                SpriteComponent sc(mPxSprite, {{0.f, 0.f}, 7.f, 7.f}, true, 2);
                sc.tint = b.col;
                em.AddComponent(p, sc);
                em.AddComponent(p, ParticleComponent{18 + (i % 10)});
            }
        }

        for (const auto& pk : pickups) {
            EntityID p = em.CreateEntity("pickup");
            em.AddComponent(p, LocationComponent{pk.loc});
            CollisionComponent pc{};
            pc.collisionBox = {{0.f, 0.f}, 48.f, 24.f};
            pc.previousCollisionBox = {pk.loc, 48.f, 24.f};
            em.AddComponent(p, pc);
            em.AddComponent(p, SpriteComponent{pk.spr, {{0.f, 0.f}, 48.f, 24.f}, true, 1, 1.f, "hit_flash"});
            em.AddComponent(p, PickupComponent{pk.tier});
        }

        if (triggeredEnd && mOnEnd) {
            mOnEnd(engine, endWon);
        }
        return kContinue;
    }

private:
    struct PendingBurst {
        Point2D loc;
        sf::Color col;
        int count;
    };
    struct PendingPickup {
        Point2D loc;
        WeaponTier tier;
        SpriteID spr;
    };

    static Rect WorldBox(EntityManager<Components...>& em, EntityID id) {
        const auto& l = em.template GetComponent<LocationComponent>(id).loc;
        const auto& b = em.template GetComponent<CollisionComponent>(id).collisionBox;
        return {{l.x + b.topLeft.x, l.y + b.topLeft.y}, b.width, b.height};
    }

    static bool Overlaps(const Rect& a, const Rect& b) {
        return a.topLeft.x < b.topLeft.x + b.width && a.topLeft.x + a.width > b.topLeft.x &&
               a.topLeft.y < b.topLeft.y + b.height && a.topLeft.y + a.height > b.topLeft.y;
    }

    static void AddScore(EntityManager<Components...>& em, int pts) {
        for (const auto& e : em) {
            if (em.template HasComponent<ScoreComponent>(e.GetID())) {
                em.template GetComponent<ScoreComponent>(e.GetID()).score += pts;
            }
        }
    }

    void SplashDamage(EngineView<Components...>* engine, EntityManager<Components...>& em,
                      size_t count, Point2D center, float radius, int dmg,
                      std::vector<PendingBurst>& bursts, std::vector<PendingPickup>& pickups) {
        bursts.push_back({center, sf::Color(255, 130, 40), 14});
        engine->GetSoundManager().GetSound("explode").play();
        TriggerShake(em, 7.f, 7.f, 8);
        for (EntityID eid = 0; eid < count; ++eid) {
            if (!em.IsValid(eid) || !em.template HasComponent<EnemyComponent>(eid) ||
                !em.template HasComponent<LocationComponent>(eid)) continue;
            Point2D pos = em.template GetComponent<LocationComponent>(eid).loc;
            if (std::hypot((pos.x + 24.f) - center.x, (pos.y + 24.f) - center.y) <= radius) {
                DamageEnemy(engine, em, eid, dmg, bursts, pickups);
            }
        }
    }

    bool DamageEnemy(EngineView<Components...>* engine, EntityManager<Components...>& em,
                     EntityID id, int dmg, std::vector<PendingBurst>& bursts,
                     std::vector<PendingPickup>& pickups) {
        if (!em.template HasComponent<HealthComponent>(id)) return false;
        auto& h = em.template GetComponent<HealthComponent>(id);
        h.hp -= dmg;
        h.hitFlashTimer = 8;
        if (em.template HasComponent<SpriteComponent>(id)) {
            em.template GetComponent<SpriteComponent>(id).shaderName = "hit_flash";
        }
        if (h.hp <= 0) {
            const auto& ai = em.template GetComponent<EnemyComponent>(id);
            Point2D pos = em.template GetComponent<LocationComponent>(id).loc;
            AddScore(em, ai.scoreValue);
            bursts.push_back({{pos.x + 24.f, pos.y + 24.f}, sf::Color(255, 120, 40), 12});
            engine->GetSoundManager().GetSound("explode").play();
            TriggerShake(em, 6.f, 6.f, 10);

            if (ai.dropsWeapon) {
                pickups.push_back({{pos.x + 16.f, 668.f}, ai.dropWeapon, ai.pickupSprite});
            }
            em.RemoveEntity(id);
            return true;
        }
        return false;
    }

    bool DamagePlayer(EngineView<Components...>* engine, EntityManager<Components...>& em,
                      EntityID id, int dmg) {
        if (!em.template HasComponent<HealthComponent>(id)) return false;
        auto& h = em.template GetComponent<HealthComponent>(id);
        if (h.invulnTimer > 0) return false;
        h.hp = std::max(0, h.hp - dmg);
        h.invulnTimer = 45;
        h.hitFlashTimer = 14;
        if (em.template HasComponent<SpriteComponent>(id)) {
            em.template GetComponent<SpriteComponent>(id).shaderName = "hit_flash";
        }
        TriggerShake(em, 9.f, 6.f, 10);
        engine->GetSoundManager().GetSound("explode").play();
        if (h.hp <= 0) {
            if (em.template HasComponent<WeaponComponent>(id)) {
                em.template GetComponent<WeaponComponent>(id).killStreak = 0;
            }
            return true;
        }
        return false;
    }

    SpriteID mPxSprite;
    std::vector<SpriteID> mShipSprites;
    SpriteID mBombSprite;
    EndCallback mOnEnd;
};

}
