#pragma once

#include <vector>
#include "Entity.h"
#include "MathUtil.h"
#include "SpriteManager.h"

namespace ECSEngine {

enum class WeaponTier { kPistol = 0, kAR = 1, kMG = 2 };
enum class EnemyKind { kPatrol, kBlaster, kBossWalker, kBossTurret, kBossCommand };

struct HealthComponent {
    int hp = 10;
    int maxHp = 10;
    int invulnTimer = 0;
    int hitFlashTimer = 0;
    HealthComponent(int h = 10) : hp(h), maxHp(h) {}
};

struct WeaponComponent {
    WeaponTier tier = WeaponTier::kPistol;
    int cooldown = 0;
    int killStreak = 0;
    bool facingRight = true;
    SpriteID bulletSprite = 0;
    std::vector<SpriteID> idleFrames, runFrames, shootFrames, jumpFrames;
};

struct ProjectileComponent {
    bool fromPlayer = true;
    int damage = 1;
    int lifetime = 75;
    float splashRadius = 0.f;
    bool isAirstrike = false;
    ProjectileComponent(bool player = true, int dmg = 1, int life = 75,
                        float splash = 0.f, bool airstrike = false)
        : fromPlayer(player), damage(dmg), lifetime(life),
          splashRadius(splash), isAirstrike(airstrike) {}
};

struct EnemyComponent {
    EnemyKind kind = EnemyKind::kPatrol;
    float homeX = 0.f;
    float patrolRange = 180.f;
    int fireTimer = 60;
    int scoreValue = 10;
    WeaponTier dropWeapon = WeaponTier::kPistol;
    bool dropsWeapon = false;
    SpriteID bulletSprite = 0;
    SpriteID pickupSprite = 0;
};

struct PickupComponent {
    WeaponTier weapon = WeaponTier::kAR;
    PickupComponent(WeaponTier w = WeaponTier::kAR) : weapon(w) {}
};

struct ParticleComponent {
    int lifetime = 20;
    ParticleComponent(int life = 20) : lifetime(life) {}
};

struct AirstrikeComponent {
    int lifetime = 110;
    int bombTimer = 10;
    SpriteID bombSprite = 0;
    AirstrikeComponent(int life = 110, int timer = 10, SpriteID spr = 0)
        : lifetime(life), bombTimer(timer), bombSprite(spr) {}
};

struct RescueComponent {
    bool unlocked = true;
};

struct HudBarComponent {
    int barType = 0;
    explicit HudBarComponent(int type = 0) : barType(type) {}
};

}
