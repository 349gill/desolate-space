#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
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

inline float ClampFloat(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

template <typename... Components>
inline void TriggerShake(EntityManager<Components...>& em, float ox, float oy, int frames) {
    for (const auto& e : em) {
        if (em.template HasComponent<CameraComponent>(e.GetID())) {
            em.AddComponent(e.GetID(), CameraShake(frames, Point2D(ox, oy)));
            return;
        }
    }
}

template <typename... Components>
inline void SpawnProjectile(EntityManager<Components...>& em, const char* name, Point2D loc,
                            Point2D vel, float boxSz, float sprSz, SpriteID spr, sf::Color tint,
                            ProjectileComponent proj) {
    EntityID id = em.CreateEntity(name);
    em.AddComponent(id, LocationComponent(loc));
    em.AddComponent(id, MovementComponent(vel));

    CollisionComponent c;
    c.collisionBox = Rect{Point2D(0.f, 0.f), boxSz, boxSz};
    c.previousCollisionBox = Rect{loc, boxSz, boxSz};
    em.AddComponent(id, c);

    SpriteComponent s(spr, Rect{Point2D(0.f, 0.f), sprSz, sprSz}, true, 2);
    s.tint = tint;
    em.AddComponent(id, s);
    em.AddComponent(id, proj);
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
        Point2D playerPos(0.f, 0.f);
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

        struct Shot {
            Point2D loc;
            Point2D vel;
            SpriteID spr;
        };
        std::vector<Shot> shots;

        size_t count = em.Size();
        for (EntityID id = 0; id < count; ++id) {
            if (!em.template HasComponent<EnemyComponent>(id) ||
                !em.template HasComponent<LocationComponent>(id) ||
                !em.template HasComponent<MovementComponent>(id)) {
                continue;
            }

            EnemyComponent& ai = em.template GetComponent<EnemyComponent>(id);
            Point2D loc = em.template GetComponent<LocationComponent>(id).loc;
            Point2D& vel = em.template GetComponent<MovementComponent>(id).velocity;

            float dx = playerPos.x - loc.x;
            float dy = playerPos.y - loc.y;
            float dist = std::sqrt(dx * dx + dy * dy);

            if (em.template HasComponent<SpriteComponent>(id)) {
                em.template GetComponent<SpriteComponent>(id).flipX = (dx < 0.f);
            }

            if (ai.kind == EnemyKind::kPatrol || ai.kind == EnemyKind::kBossWalker) {
                float spd = (ai.kind == EnemyKind::kBossWalker) ? 3.5f : 2.5f;
                if (vel.x == 0.f) vel.x = spd;
                if (em.template HasComponent<CollisionComponent>(id)) {
                    const CollisionComponent& col = em.template GetComponent<CollisionComponent>(id);
                    if (col.onRightWall) vel.x = -spd;
                    else if (col.onLeftWall) vel.x = spd;
                }
                if (loc.x > ai.homeX + ai.patrolRange) vel.x = -spd;
                if (loc.x < ai.homeX - ai.patrolRange) vel.x = spd;
            } else if (ai.kind == EnemyKind::kBossCommand) {
                if (dist < 800.f) vel.x = ClampFloat(dx * 0.015f, -3.5f, 3.5f);
                else vel.x = 0.f;
            }

            if (ai.kind != EnemyKind::kPatrol && dist < 740.f) {
                ai.fireTimer -= 1;
                if (ai.fireTimer <= 0) {
                    bool enraged = false;
                    if (ai.kind == EnemyKind::kBossCommand && em.template HasComponent<HealthComponent>(id)) {
                        enraged = (em.template GetComponent<HealthComponent>(id).hp <= 55);
                    }

                    if (ai.kind == EnemyKind::kBlaster) ai.fireTimer = 88;
                    else if (enraged) ai.fireTimer = 44;
                    else ai.fireTimer = 62;

                    int numShots = 1;
                    if (enraged) numShots = 5;
                    else if (ai.kind == EnemyKind::kBossTurret) numShots = 3;

                    float baseAng = std::atan2(dy, dx);
                    for (int s = 0; s < numShots; ++s) {
                        float ang = baseAng + static_cast<float>(s - numShots / 2) * 0.16f;
                        Shot sh;
                        sh.loc = Point2D(loc.x + 24.f, loc.y + 24.f);
                        sh.vel = Point2D(std::cos(ang) * 10.f, std::sin(ang) * 10.f);
                        sh.spr = ai.bulletSprite;
                        shots.push_back(sh);
                    }
                    engine->GetSoundManager().GetSound("mg").play();
                }
            }
        }

        for (size_t i = 0; i < shots.size(); ++i) {
            SpawnProjectile(em, "ebullet", shots[i].loc, shots[i].vel, 18.f, 22.f,
                            shots[i].spr, sf::Color::White, ProjectileComponent(false, 1, 110));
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

        std::vector<Point2D> targets;
        std::vector<EntityID> readyShips;

        size_t count = em.Size();
        for (EntityID id = 0; id < count; ++id) {
            if (!em.IsValid(id)) continue;

            if (em.template HasComponent<ParticleComponent>(id)) {
                ParticleComponent& part = em.template GetComponent<ParticleComponent>(id);
                part.lifetime -= 1;
                if (part.lifetime <= 0) {
                    em.RemoveEntity(id);
                    continue;
                }
            }

            if (em.template HasComponent<ProjectileComponent>(id)) {
                ProjectileComponent& proj = em.template GetComponent<ProjectileComponent>(id);
                proj.lifetime -= 1;
                if (proj.lifetime <= 0) {
                    em.RemoveEntity(id);
                    continue;
                }
            }

            if (em.template HasComponent<EnemyComponent>(id) &&
                em.template HasComponent<LocationComponent>(id)) {
                Point2D p = em.template GetComponent<LocationComponent>(id).loc;
                if (em.template HasComponent<CollisionComponent>(id)) {
                    const Rect& cb = em.template GetComponent<CollisionComponent>(id).collisionBox;
                    p.x += cb.topLeft.x + cb.width * 0.5f;
                    p.y += cb.topLeft.y + cb.height * 0.5f;
                }
                targets.push_back(p);
            }

            if (em.template HasComponent<AirstrikeComponent>(id)) {
                AirstrikeComponent& air = em.template GetComponent<AirstrikeComponent>(id);
                air.lifetime -= 1;
                if (air.lifetime <= 0) {
                    em.RemoveEntity(id);
                    continue;
                }
                air.bombTimer -= 1;
                if (air.bombTimer <= 0 && em.template HasComponent<LocationComponent>(id)) {
                    readyShips.push_back(id);
                }
            }

            if (em.template HasComponent<HealthComponent>(id)) {
                HealthComponent& h = em.template GetComponent<HealthComponent>(id);
                if (h.invulnTimer > 0) h.invulnTimer -= 1;
                if (h.hitFlashTimer > 0) {
                    h.hitFlashTimer -= 1;
                    if (h.hitFlashTimer == 0 && em.template HasComponent<SpriteComponent>(id)) {
                        em.template GetComponent<SpriteComponent>(id).shaderName.clear();
                    }
                }
                if (em.template HasComponent<InputComponent>(id)) {
                    playerHp = h.hp;
                }
            }

            if (em.template HasComponent<InputComponent>(id) &&
                em.template HasComponent<WeaponComponent>(id)) {
                const WeaponComponent& w = em.template GetComponent<WeaponComponent>(id);
                playerTier = w.tier;
                playerStreak = w.killStreak;
            }
        }

        struct Bomb {
            Point2D loc;
            Point2D vel;
            SpriteID spr;
        };
        std::vector<Bomb> bombs;

        for (size_t i = 0; i < readyShips.size(); ++i) {
            EntityID sid = readyShips[i];
            AirstrikeComponent& air = em.template GetComponent<AirstrikeComponent>(sid);
            Point2D p = em.template GetComponent<LocationComponent>(sid).loc;
            Point2D origin(p.x + 34.f, p.y + 34.f);

            float bestDist = 780.f;
            Point2D best(0.f, 0.f);
            bool found = false;

            for (size_t t = 0; t < targets.size(); ++t) {
                float dx = targets[t].x - origin.x;
                float dy = targets[t].y - origin.y;
                float d = std::sqrt(dx * dx + dy * dy);
                if (d < bestDist) {
                    bestDist = d;
                    best = targets[t];
                    found = true;
                }
            }

            if (found) {
                air.bombTimer = 20;
                float denom = (bestDist > 1.f) ? bestDist : 1.f;
                float inv = 18.f / denom;
                Bomb b;
                b.loc = origin;
                b.vel = Point2D((best.x - origin.x) * inv, (best.y - origin.y) * inv);
                b.spr = air.bombSprite;
                bombs.push_back(b);
            } else {
                air.bombTimer = 5;
            }
        }

        if (!bombs.empty()) {
            engine->GetSoundManager().GetSound("ar").play();
        }
        for (size_t i = 0; i < bombs.size(); ++i) {
            SpawnProjectile(em, "abomb", bombs[i].loc, bombs[i].vel, 24.f, 26.f, bombs[i].spr,
                            sf::Color(255, 195, 70), ProjectileComponent(true, 6, 80, 110.f, true));
        }

        for (const auto& e : em) {
            EntityID id = e.GetID();
            if (!em.template HasComponent<HudBarComponent>(id) ||
                !em.template HasComponent<SpriteComponent>(id)) {
                continue;
            }

            int type = em.template GetComponent<HudBarComponent>(id).barType;
            SpriteComponent& spr = em.template GetComponent<SpriteComponent>(id);

            if (type == 0) {
                int hp = (playerHp > 0) ? playerHp : 0;
                spr.bounds.width = static_cast<float>(hp) * 16.f;
                if (playerHp > 6) spr.tint = sf::Color(70, 220, 110);
                else if (playerHp > 3) spr.tint = sf::Color(240, 200, 50);
                else spr.tint = sf::Color(235, 65, 65);
            } else if (type == 1) {
                spr.bounds.width = static_cast<float>(static_cast<int>(playerTier) + 1) * 53.33f;
                if (playerTier == WeaponTier::kPistol) spr.tint = sf::Color(100, 190, 255);
                else if (playerTier == WeaponTier::kAR) spr.tint = sf::Color(90, 235, 130);
                else spr.tint = sf::Color(255, 205, 60);
            } else {
                int streak = playerStreak;
                if (streak < 0) streak = 0;
                if (streak > 5) streak = 5;
                spr.bounds.width = static_cast<float>(streak) * 32.f;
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
        : mPxSprite(pxSprite),
          mShipSprites(std::move(shipSprites)),
          mBombSprite(bombSprite),
          mOnEnd(std::move(onEnd)) {}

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
        for (EntityID id = 0; id < count && !triggeredEnd; ++id) {
            if (!em.template HasComponent<CollisionComponent>(id) ||
                !em.template HasComponent<LocationComponent>(id) ||
                !em.template HasComponent<MovementComponent>(id)) {
                continue;
            }

            CollisionComponent& boxA = em.template GetComponent<CollisionComponent>(id);
            if (boxA.staticEntity) continue;

            bool isPlayer = em.template HasComponent<InputComponent>(id);
            bool isProj = em.template HasComponent<ProjectileComponent>(id);
            bool wasOnGround = (boxA.onGround != 0);
            boxA.onCeiling = 0;
            boxA.onGround = 0;
            boxA.onLeftWall = 0;
            boxA.onRightWall = 0;

            LocationComponent& locA = em.template GetComponent<LocationComponent>(id);
            MovementComponent& moveA = em.template GetComponent<MovementComponent>(id);
            float rest = (isPlayer || em.template HasComponent<EnemyComponent>(id)) ? 0.f : -0.8f;

            if (isPlayer && locA.loc.y > 900.f) {
                if (DamagePlayer(engine, em, id, 2)) {
                    triggeredEnd = true;
                    break;
                }
                if (em.template HasComponent<RespawnComponent>(id)) {
                    locA.loc = em.template GetComponent<RespawnComponent>(id).loc;
                    moveA.velocity = Point2D(0.f, 0.f);
                }
                continue;
            }

            for (EntityID id2 = 0; id2 < count; ++id2) {
                if (id == id2 || !em.IsValid(id) || !em.IsValid(id2)) continue;
                if (!em.template HasComponent<CollisionComponent>(id2) ||
                    !em.template HasComponent<LocationComponent>(id2)) {
                    continue;
                }

                const LocationComponent& locB = em.template GetComponent<LocationComponent>(id2);
                if (std::abs(locA.loc.x - locB.loc.x) > 240.f ||
                    std::abs(locA.loc.y - locB.loc.y) > 240.f) {
                    continue;
                }

                Rect rA = WorldBox(em, id);
                Rect rB = WorldBox(em, id2);
                if (!Overlaps(rA, rB)) continue;

                const CollisionComponent& boxB = em.template GetComponent<CollisionComponent>(id2);

                if (isProj) {
                    ProjectileComponent proj = em.template GetComponent<ProjectileComponent>(id);
                    if (boxB.staticEntity) {
                        if (proj.splashRadius > 0.f) {
                            SplashDamage(engine, em, count, locA.loc, proj.splashRadius, proj.damage, bursts, pickups);
                        } else {
                            bursts.push_back(PendingBurst{locA.loc, sf::Color(255, 190, 90), 5});
                        }
                        em.RemoveEntity(id);
                        break;
                    }
                    if (proj.fromPlayer && em.template HasComponent<EnemyComponent>(id2)) {
                        if (proj.splashRadius > 0.f) {
                            SplashDamage(engine, em, count, locA.loc, proj.splashRadius, proj.damage, bursts, pickups);
                        } else {
                            bool killed = DamageEnemy(engine, em, id2, proj.damage, bursts, pickups);
                            if (killed && !proj.isAirstrike) {
                                playerGunKills += 1;
                            }
                        }
                        em.RemoveEntity(id);
                        break;
                    }
                    if (!proj.fromPlayer && em.template HasComponent<InputComponent>(id2)) {
                        if (DamagePlayer(engine, em, id2, proj.damage)) {
                            triggeredEnd = true;
                        }
                        em.RemoveEntity(id);
                        break;
                    }
                    continue;
                }

                if (isPlayer && boxB.doesDamage) {
                    if (DamagePlayer(engine, em, id, 2)) {
                        triggeredEnd = true;
                    } else {
                        moveA.velocity.y = -18.f;
                    }
                    break;
                }

                if (boxB.staticEntity) {
                    ResolveStatic(engine, em, locA, moveA, boxA, isPlayer, wasOnGround, rest, rA, rB);
                    continue;
                }

                if (isPlayer) {
                    if (em.template HasComponent<EnemyComponent>(id2)) {
                        if (DamagePlayer(engine, em, id, 1)) {
                            triggeredEnd = true;
                            break;
                        }
                    } else if (em.template HasComponent<PickupComponent>(id2)) {
                        WeaponTier tier = em.template GetComponent<PickupComponent>(id2).weapon;
                        if (em.template HasComponent<WeaponComponent>(id)) {
                            WeaponComponent& w = em.template GetComponent<WeaponComponent>(id);
                            if (tier > w.tier) w.tier = tier;
                        }
                        if (em.template HasComponent<HealthComponent>(id)) {
                            HealthComponent& h = em.template GetComponent<HealthComponent>(id);
                            h.hp = h.maxHp;
                        }
                        if (em.template HasComponent<RespawnComponent>(id)) {
                            em.template GetComponent<RespawnComponent>(id).loc = Point2D(locB.loc.x, locB.loc.y - 40.f);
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
        }

        if (playerGunKills > 0 && !triggeredEnd) {
            TryAirstrike(engine, scene, em, playerGunKills);
        }
        FlushSpawns(em, bursts, pickups);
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
        const Point2D& l = em.template GetComponent<LocationComponent>(id).loc;
        const Rect& b = em.template GetComponent<CollisionComponent>(id).collisionBox;
        return Rect{Point2D(l.x + b.topLeft.x, l.y + b.topLeft.y), b.width, b.height};
    }

    static bool Overlaps(const Rect& a, const Rect& b) {
        return a.topLeft.x < b.topLeft.x + b.width &&
               a.topLeft.x + a.width > b.topLeft.x &&
               a.topLeft.y < b.topLeft.y + b.height &&
               a.topLeft.y + a.height > b.topLeft.y;
    }

    static void AddScore(EntityManager<Components...>& em, int pts) {
        for (const auto& e : em) {
            if (em.template HasComponent<ScoreComponent>(e.GetID())) {
                em.template GetComponent<ScoreComponent>(e.GetID()).score += pts;
            }
        }
    }

    static void ResolveStatic(EngineView<Components...>* engine, EntityManager<Components...>& em,
                              LocationComponent& locA, MovementComponent& moveA,
                              CollisionComponent& boxA, bool isPlayer, bool wasOnGround,
                              float rest, const Rect& rA, const Rect& rB) {
        float overX = std::min(rA.topLeft.x + rA.width, rB.topLeft.x + rB.width) -
                      std::max(rA.topLeft.x, rB.topLeft.x);
        float overY = std::min(rA.topLeft.y + rA.height, rB.topLeft.y + rB.height) -
                      std::max(rA.topLeft.y, rB.topLeft.y);
        const Rect& pA = boxA.previousCollisionBox;

        if (pA.topLeft.y < rB.topLeft.y + rB.height && pA.topLeft.y + pA.height > rB.topLeft.y) {
            bool right = (pA.topLeft.x < rB.topLeft.x);
            float impact = std::abs(moveA.velocity.x);
            if (right) {
                locA.loc.x -= overX;
                boxA.onRightWall = 1;
            } else {
                locA.loc.x += overX;
                boxA.onLeftWall = 1;
            }
            moveA.velocity.x *= rest;
            if (isPlayer && impact > 10.f) {
                TriggerShake(em, std::min(impact * 0.4f, 14.f), 0.f, 6);
            }
        } else {
            bool downHit = (pA.topLeft.y < rB.topLeft.y);
            float impact = std::abs(moveA.velocity.y);
            if (downHit) {
                locA.loc.y -= overY;
                boxA.onGround = 1;
                if (isPlayer && !wasOnGround) {
                    engine->GetSoundManager().GetSound("land").play();
                    if (impact > 8.f) {
                        TriggerShake(em, 0.f, std::min(impact * 0.35f, 12.f), 6);
                    }
                }
            } else {
                locA.loc.y += overY;
                boxA.onCeiling = 1;
                if (isPlayer && impact > 8.f) {
                    TriggerShake(em, 0.f, std::min(impact * 0.3f, 10.f), 5);
                }
            }
            moveA.velocity.y *= rest;
        }
    }

    void TryAirstrike(EngineView<Components...>* engine, SceneView<Components...>* scene, EntityManager<Components...>& em, int kills) {
        bool ready = false;
        for (const auto& e : em) {
            EntityID pid = e.GetID();
            if (em.template HasComponent<InputComponent>(pid) &&
                em.template HasComponent<WeaponComponent>(pid)) {
                WeaponComponent& w = em.template GetComponent<WeaponComponent>(pid);
                w.killStreak += kills;
                if (w.killStreak >= 5) {
                    w.killStreak = 0;
                    ready = true;
                }
                break;
            }
        }
        if (!ready || mShipSprites.empty()) return;

        float camX = scene->GetWindowManager().GetWorldCenter().x;
        for (size_t i = 0; i < 3; ++i) {
            EntityID ship = em.CreateEntity("airstrike");
            float sx = camX - 620.f - static_cast<float>(i) * 90.f;
            float sy = 95.f + static_cast<float>(i) * 75.f;
            em.AddComponent(ship, LocationComponent(sx, sy));
            em.AddComponent(ship, MovementComponent(18.f, 0.f));

            SpriteID sid = mShipSprites[i % mShipSprites.size()];
            SpriteComponent spr(sid, Rect{Point2D(0.f, 0.f), 68.f, 68.f}, true, 3);
            spr.rotate90 = true;
            em.AddComponent(ship, spr);
            em.AddComponent(ship, AirstrikeComponent(105, 8 + static_cast<int>(i) * 6, mBombSprite));
        }
        engine->GetSoundManager().GetSound("pickup").play();
        TriggerShake(em, 5.f, 5.f, 10);
    }

    void FlushSpawns(EntityManager<Components...>& em, const std::vector<PendingBurst>& bursts,
                     const std::vector<PendingPickup>& pickups) {
        for (size_t b = 0; b < bursts.size(); ++b) {
            for (int i = 0; i < bursts[b].count; ++i) {
                float ang = static_cast<float>(i) * (6.28318f / static_cast<float>(bursts[b].count));
                float spd = 3.f + static_cast<float>((i * 7) % 6);
                EntityID p = em.CreateEntity("particle");
                em.AddComponent(p, LocationComponent(bursts[b].loc));
                em.AddComponent(p, MovementComponent(std::cos(ang) * spd, std::sin(ang) * spd));
                SpriteComponent sc(mPxSprite, Rect{Point2D(0.f, 0.f), 7.f, 7.f}, true, 2);
                sc.tint = bursts[b].col;
                em.AddComponent(p, sc);
                em.AddComponent(p, ParticleComponent(18 + (i % 10)));
            }
        }
        for (size_t i = 0; i < pickups.size(); ++i) {
            EntityID p = em.CreateEntity("pickup");
            em.AddComponent(p, LocationComponent(pickups[i].loc));
            CollisionComponent pc;
            pc.collisionBox = Rect{Point2D(0.f, 0.f), 48.f, 24.f};
            pc.previousCollisionBox = Rect{pickups[i].loc, 48.f, 24.f};
            em.AddComponent(p, pc);
            em.AddComponent(p, SpriteComponent(pickups[i].spr, Rect{Point2D(0.f, 0.f), 48.f, 24.f},
                                               true, 1, 1.f, "hit_flash"));
            em.AddComponent(p, PickupComponent(pickups[i].tier));
        }
    }

    void SplashDamage(EngineView<Components...>* engine, EntityManager<Components...>& em,
                      size_t count, Point2D center, float radius, int dmg,
                      std::vector<PendingBurst>& bursts, std::vector<PendingPickup>& pickups) {
        bursts.push_back(PendingBurst{center, sf::Color(255, 130, 40), 14});
        engine->GetSoundManager().GetSound("explode").play();
        TriggerShake(em, 7.f, 7.f, 8);

        for (EntityID eid = 0; eid < count; ++eid) {
            if (!em.IsValid(eid) ||
                !em.template HasComponent<EnemyComponent>(eid) ||
                !em.template HasComponent<LocationComponent>(eid)) {
                continue;
            }
            Point2D pos = em.template GetComponent<LocationComponent>(eid).loc;
            float dx = (pos.x + 24.f) - center.x;
            float dy = (pos.y + 24.f) - center.y;
            if (std::sqrt(dx * dx + dy * dy) <= radius) {
                DamageEnemy(engine, em, eid, dmg, bursts, pickups);
            }
        }
    }

    bool DamageEnemy(EngineView<Components...>* engine, EntityManager<Components...>& em, EntityID id, int dmg, std::vector<PendingBurst>& bursts, std::vector<PendingPickup>& pickups) {
        if (!em.template HasComponent<HealthComponent>(id)) return false;
        HealthComponent& h = em.template GetComponent<HealthComponent>(id);
        h.hp -= dmg;
        h.hitFlashTimer = 8;
        if (em.template HasComponent<SpriteComponent>(id)) {
            em.template GetComponent<SpriteComponent>(id).shaderName = "hit_flash";
        }
        if (h.hp <= 0) {
            const EnemyComponent& ai = em.template GetComponent<EnemyComponent>(id);
            Point2D pos = em.template GetComponent<LocationComponent>(id).loc;
            AddScore(em, ai.scoreValue);
            bursts.push_back(PendingBurst{Point2D(pos.x + 24.f, pos.y + 24.f), sf::Color(255, 120, 40), 12});
            engine->GetSoundManager().GetSound("explode").play();
            TriggerShake(em, 6.f, 6.f, 10);

            if (ai.dropsWeapon) {
                pickups.push_back(PendingPickup{Point2D(pos.x + 16.f, 668.f), ai.dropWeapon, ai.pickupSprite});
            }
            em.RemoveEntity(id);
            return true;
        }
        return false;
    }

    bool DamagePlayer(EngineView<Components...>* engine, EntityManager<Components...>& em, EntityID id, int dmg) {
        if (!em.template HasComponent<HealthComponent>(id)) return false;
        HealthComponent& h = em.template GetComponent<HealthComponent>(id);
        if (h.invulnTimer > 0) return false;
        h.hp -= dmg;
        if (h.hp < 0) h.hp = 0;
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
