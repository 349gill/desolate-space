#include <iostream>
#include <memory>
#include <string>
#include <vector>
#include <array>
#include <cstdint>

#include "AnimationSystem.h"
#include "CameraComponent.h"
#include "CameraSystem.h"
#include "CollisionComponent.h"
#include "CollisionLateSystem.h"
#include "CombatComponents.h"
#include "CombatSystems.h"
#include "DebugDrawSystem.h"
#include "ECSEngine.h"
#include "GravitySystem.h"
#include "InputComponent.h"
#include "InputSystem.h"
#include "LocationComponent.h"
#include "MovementSystem.h"
#include "OverlayMenuSystem.h"
#include "ProcessEventsSystem.h"
#include "ScoreComponent.h"
#include "ScoreSystem.h"
#include "SpawnComponent.h"
#include "SpriteComponent.h"
#include "SpriteSystem.h"

#define COMPONENTS                                                                                 \
        ECSEngine::LocationComponent, ECSEngine::MovementComponent, ECSEngine::CollisionComponent,     \
        ECSEngine::SpriteComponent, ECSEngine::SpawnComponent, ECSEngine::CameraComponent,         \
        ECSEngine::CameraFollower, ECSEngine::InputComponent, ECSEngine::GravityComponent,         \
        ECSEngine::CameraShake, ECSEngine::ScoreComponent, ECSEngine::RespawnComponent,            \
        ECSEngine::HealthComponent, ECSEngine::WeaponComponent, ECSEngine::ProjectileComponent,    \
        ECSEngine::EnemyComponent, ECSEngine::PickupComponent, ECSEngine::ParticleComponent,       \
        ECSEngine::AirstrikeComponent, ECSEngine::RescueComponent, ECSEngine::HudBarComponent

using Engine = ECSEngine::ECSEngine<COMPONENTS>;
using EngineV = ECSEngine::EngineView<COMPONENTS>;
using ScenePtr = std::shared_ptr<ECSEngine::SceneView<COMPONENTS>>;
using ECSEngine::EntityID;
using ECSEngine::Point2D;
using ECSEngine::Rect;
using ECSEngine::SpriteID;

std::string gPath = "../../assets/";

static ECSEngine::CollisionComponent MakeBox(Point2D loc, Rect b, bool isStatic, bool dmg = false) {
    ECSEngine::CollisionComponent c{};
    c.staticEntity = isStatic ? 1 : 0;
    c.doesDamage = dmg ? 1 : 0;
    c.collisionBox = b;
    c.previousCollisionBox = {{loc.x + b.topLeft.x, loc.y + b.topLeft.y}, b.width, b.height};
    return c;
}

static void AddParallax(ScenePtr& scene, float winH) {
    auto& em = scene->GetEntityManager();
    auto& sp = scene->GetSpriteManager();
    struct Layer { const char* file; int lyr; float par; const char* sh; };
    const Layer layers[3] = {
        {"rocky-nowater-far.png", -3, 0.12f, "heat_haze"},
        {"rocky-nowater-mid.png", -2, 0.35f, "heat_haze"},
        {"rocky-nowater-close.png", -1, 0.65f, ""},
    };
    for (const auto& l : layers) {
        SpriteID sid = sp.RegisterTexture(gPath + l.file, {{0.f, 0.f}, 0.f, 0.f});
        EntityID e = em.CreateEntity(l.file);
        ECSEngine::SpriteComponent sc(sid, {{0.f, 0.f}, 0.f, winH}, true, l.lyr, l.par, l.sh);
        sc.tileHorizontal = true;
        em.AddComponent(e, sc);
    }
}

static ScenePtr BuildMainMenu(EngineV* engine);
static void LaunchGameplay(EngineV* engine);

static ScenePtr BuildOverlay(EngineV* engine, const std::string& panelFile,
                             bool drawsBelow,
                             ECSEngine::OverlayMenuSystem<COMPONENTS>::Action onOk,
                             ECSEngine::OverlayMenuSystem<COMPONENTS>::Action onBack) {
    auto sc = engine->MakeScene();
    sc->SetPausesBelow(true);
    sc->SetDrawsBelow(drawsBelow);
    auto& em = sc->GetEntityManager();
    auto& sp = sc->GetSpriteManager();
    Rect win = sc->GetWindowManager().GetWindowBounds();

    SpriteID panel = sp.RegisterTexture(gPath + panelFile, {{0.f, 0.f}, 0.f, 0.f});
    EntityID ui = em.CreateEntity("panel");
    em.AddComponent(ui, ECSEngine::SpriteComponent{
                            panel, {{(win.width - 520.f) * 0.5f, (win.height - 220.f) * 0.5f}, 520.f, 220.f},
                            false, 10});

    auto& sm = sc->GetSystemManager();
    sm.AddSystem(std::make_unique<ECSEngine::OverlayMenuSystem<COMPONENTS>>(std::move(onOk), std::move(onBack)));
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    return sc;
}

// Helpers
static void DrawGlyph(sf::Image& img, char ch, unsigned int ox, unsigned int oy, sf::Color col) {
    static const struct { char c; std::array<std::uint8_t, 7> r; } kFont[] = {
        {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
        {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
        {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
        {'3', {0x0E, 0x11, 0x01, 0x06, 0x01, 0x11, 0x0E}},
        {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
        {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
        {'6', {0x0E, 0x10, 0x1E, 0x11, 0x11, 0x11, 0x0E}},
        {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
        {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
        {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
        {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
        {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
        {'G', {0x0E, 0x11, 0x10, 0x13, 0x11, 0x11, 0x0E}},
        {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
        {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
        {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
        {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
        {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
        {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
        {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
        {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
        {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
        {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    };
    for (const auto& g : kFont) {
        if (g.c != ch) continue;
        for (unsigned int y = 0; y < 7; ++y) {
            for (unsigned int x = 0; x < 5; ++x) {
                if (g.r[y] & (0x10u >> x)) img.setPixel({ox + x, oy + y}, col);
            }
        }
        return;
    }
}

static void DrawPixelText(sf::Image& img, const std::string& text, unsigned int ox, unsigned int oy, sf::Color col) {
    for (size_t i = 0; i < text.size(); ++i) {
        DrawGlyph(img, text[i], ox + static_cast<unsigned int>(i) * 6u, oy, col);
    }
}

static sf::Image MakeBorderedPanel(unsigned int w, unsigned int h) {
    sf::Image img({w, h}, sf::Color(24, 14, 20, 225));
    sf::Color border(235, 130, 80, 255);
    for (unsigned int x = 0; x < w; ++x) {
        img.setPixel({x, 0u}, border);
        img.setPixel({x, h - 1u}, border);
    }
    for (unsigned int y = 0; y < h; ++y) {
        img.setPixel({0u, y}, border);
        img.setPixel({w - 1u, y}, border);
    }
    return img;
}

static void LaunchGameplay(EngineV* engine) {
    auto scene = engine->MakeScene();
    scene->SetPausesBelow(true);
    scene->SetDrawsBelow(false);

    auto& em = scene->GetEntityManager();
    auto& sp = scene->GetSpriteManager();
    auto& sh = scene->GetShaderManager();
    Rect win = scene->GetWindowManager().GetWindowBounds();

    sh.RegisterShader(gPath + "shaders/hit_flash.frag", "hit_flash");
    sh.RegisterShader(gPath + "shaders/heat_haze.frag", "heat_haze");

    AddParallax(scene, win.height);

    SpriteID tileGround = sp.RegisterTexture(gPath + "mars_tiles.png", {{0.f, 0.f}, 32.f, 32.f});
    SpriteID tileWall   = sp.RegisterTexture(gPath + "mars_tiles.png", {{32.f, 0.f}, 32.f, 32.f});
    SpriteID tilePlat   = sp.RegisterTexture(gPath + "mars_tiles.png", {{64.f, 0.f}, 32.f, 32.f});
    SpriteID tileSpike  = sp.RegisterTexture(gPath + "mars_tiles.png", {{96.f, 0.f}, 32.f, 32.f});

    auto loadEnemyRow = [&](int row, int count) {
        std::vector<SpriteID> ids;
        for (int c = 0; c < count; ++c) {
            ids.push_back(sp.RegisterTexture(
                gPath + "enemies.png",
                {{static_cast<float>(c) * 48.f, static_cast<float>(row) * 48.f}, 48.f, 48.f}));
        }
        return ids;
    };
    auto gruntFrames  = loadEnemyRow(0, 3);
    auto turretFrames = loadEnemyRow(1, 3);
    auto eShotFrames  = loadEnemyRow(3, 3);
    auto bossFrames   = loadEnemyRow(4, 4);

    // Ships
    SpriteID shipsFull = sp.RegisterTexture(gPath + "ships.png", {{0.f, 0.f}, 0.f, 0.f});
    auto shipSheetSz = sp.GetRect(shipsFull).size;
    float shipW = static_cast<float>(shipSheetSz.x) / 10.f;
    float shipH = static_cast<float>(shipSheetSz.y);

    std::vector<SpriteID> airstrikeSprites;
    for (int col : {0, 5, 6, 9}) {
        airstrikeSprites.push_back(sp.RegisterTexture(
            gPath + "ships.png", {{static_cast<float>(col) * shipW, 0.f}, shipW, shipH}));
    }

    SpriteID bulletSpr = sp.RegisterTexture(gPath + "bullet.png", {{0.f, 0.f}, 0.f, 0.f});
    SpriteID pxSpr     = sp.RegisterTexture(gPath + "white_px.png", {{0.f, 0.f}, 0.f, 0.f});
    SpriteID arPick    = sp.RegisterTexture(gPath + "pickups.png", {{0.f, 0.f}, 32.f, 16.f});
    SpriteID mgPick    = sp.RegisterTexture(gPath + "pickups.png", {{32.f, 0.f}, 32.f, 16.f});
    SpriteID shipSpr   = sp.RegisterTexture(gPath + "ships.png", {{2.f * shipW, 0.f}, shipW, shipH});

    auto placeTile = [&](float x, float y, SpriteID tid, bool spike = false) {
        EntityID e = em.CreateEntity("tile");
        em.AddComponent(e, ECSEngine::LocationComponent{x, y});
        em.AddComponent(e, ECSEngine::SpriteComponent{tid, {{0.f, 0.f}, 64.f, 64.f}, true, 0});
        em.AddComponent(e, MakeBox({x, y}, {{0.f, 0.f}, 64.f, 64.f}, true, spike));
    };

    for (int col = 0; col < 420; ++col) {
        float x = static_cast<float>(col) * 64.f;
        bool dashGap = (col >= 120 && col <= 125) ||
                       (col >= 235 && col <= 240) ||
                       (col >= 248 && col <= 253) ||
                       (col >= 362 && col <= 367);
        bool spikePit = (col >= 14 && col <= 15) ||
                        (col >= 38 && col <= 41) ||
                        (col >= 53 && col <= 55) ||
                        (col >= 73 && col <= 75) ||
                        (col >= 148 && col <= 150) ||
                        (col >= 179 && col <= 181) ||
                        (col >= 196 && col <= 198) ||
                        (col >= 256 && col <= 260) ||
                        (col >= 289 && col <= 291) ||
                        (col >= 324 && col <= 327) ||
                        (col >= 387 && col <= 390);
        placeTile(x, 704.f, (dashGap || spikePit) ? tileSpike : tileGround, dashGap || spikePit);
        if (dashGap) placeTile(x, 512.f, tileWall);

        if (col == 0 || col == 419) {
            for (int r = 0; r < 11; ++r) placeTile(x, static_cast<float>(r) * 64.f, tileWall);
        }
        if (col == 24 || col == 87 || col == 154 || col == 344) {
            for (int r = 4; r <= 8; ++r) placeTile(x, static_cast<float>(r) * 64.f, tileWall);
        }
        if (col == 27 || col == 90 || col == 157 || col == 347) {
            for (int r = 4; r <= 10; ++r) placeTile(x, static_cast<float>(r) * 64.f, tileWall);
        }

        if ((col >= 39 && col <= 40) || (col >= 73 && col <= 74) ||
            (col >= 116 && col <= 118) || (col >= 257 && col <= 259) ||
            (col >= 325 && col <= 326) || (col >= 388 && col <= 389)) {
            placeTile(x, 576.f, tilePlat);
        }

        bool midPlat = (col >= 8 && col <= 15) || (col >= 32 && col <= 36) ||
                       (col >= 46 && col <= 52) || (col >= 66 && col <= 72) ||
                       (col >= 79 && col <= 84) || (col >= 108 && col <= 114) ||
                       (col >= 134 && col <= 140) || (col >= 143 && col <= 147) ||
                       (col >= 172 && col <= 179) || (col >= 188 && col <= 194) ||
                       (col >= 220 && col <= 226) || (col >= 262 && col <= 269) ||
                       (col >= 282 && col <= 289) || (col >= 294 && col <= 300) ||
                       (col >= 330 && col <= 336) || (col >= 355 && col <= 360) ||
                       (col >= 374 && col <= 381);
        if (midPlat) {
            placeTile(x, 512.f, tilePlat);
        }

        bool highPlat = (col >= 17 && col <= 22) || (col >= 28 && col <= 33) ||
                        (col >= 56 && col <= 62) || (col >= 70 && col <= 75) ||
                        (col >= 138 && col <= 143) || (col >= 158 && col <= 164) ||
                        (col >= 178 && col <= 184) || (col >= 226 && col <= 232) ||
                        (col >= 272 && col <= 278) || (col >= 290 && col <= 296) ||
                        (col >= 334 && col <= 339) || (col >= 348 && col <= 354) ||
                        (col >= 378 && col <= 384);
        if (highPlat) {
            placeTile(x, 384.f, tilePlat);
        }

        if (col == 13 || col == 50 || col == 111 || col == 139 ||
            col == 190 || col == 267 || col == 297 || col == 379) {
            placeTile(x, 448.f, tileSpike, true);
        }
        if (col == 59 || col == 181 || col == 229 || col == 336) {
            placeTile(x, 320.f, tileSpike, true);
        }
    }

    auto spawnEnemy = [&](float col, float y, ECSEngine::EnemyKind kind, int hp, float sz,
                          const std::vector<SpriteID>& frames, bool drop = false,
                          ECSEngine::WeaponTier dropW = ECSEngine::WeaponTier::kAR,
                          SpriteID dropS = 0) {
        Point2D loc(col * 64.f, y);
        EntityID e = em.CreateEntity("enemy");
        em.AddComponent(e, ECSEngine::LocationComponent{loc});
        em.AddComponent(e, ECSEngine::MovementComponent{0.f, 0.f});
        em.AddComponent(e, ECSEngine::GravityComponent{{0.f, 1.f}});
        em.AddComponent(e, MakeBox(loc, {{4.f, 4.f}, sz - 8.f, sz - 4.f}, false));
        ECSEngine::SpriteComponent spr(frames[0], {{0.f, 0.f}, sz, sz}, true, 1);
        spr.SetAnim(frames, 10);
        em.AddComponent(e, spr);
        em.AddComponent(e, ECSEngine::HealthComponent{hp});
        ECSEngine::EnemyComponent ai{};
        ai.kind = kind;
        ai.homeX = loc.x;
        ai.bulletSprite = eShotFrames[1];
        ai.dropsWeapon = drop;
        ai.dropWeapon = dropW;
        ai.pickupSprite = dropS;
        ai.scoreValue = drop ? 50 : (kind == ECSEngine::EnemyKind::kBossCommand ? 100 : 10);
        em.AddComponent(e, ai);
    };

    spawnEnemy(11.f, 620.f, ECSEngine::EnemyKind::kPatrol, 6, 48.f, gruntFrames);
    spawnEnemy(18.f, 620.f, ECSEngine::EnemyKind::kPatrol, 6, 48.f, gruntFrames);
    spawnEnemy(34.f, 620.f, ECSEngine::EnemyKind::kPatrol, 8, 48.f, gruntFrames);
    spawnEnemy(48.f, 440.f, ECSEngine::EnemyKind::kBlaster, 8, 48.f, gruntFrames);
    spawnEnemy(58.f, 620.f, ECSEngine::EnemyKind::kPatrol, 8, 48.f, gruntFrames);
    spawnEnemy(68.f, 440.f, ECSEngine::EnemyKind::kBlaster, 8, 48.f, gruntFrames);
    spawnEnemy(78.f, 620.f, ECSEngine::EnemyKind::kPatrol, 10, 48.f, gruntFrames);
    spawnEnemy(84.f, 620.f, ECSEngine::EnemyKind::kBlaster, 10, 48.f, gruntFrames);
    spawnEnemy(96.f, 580.f, ECSEngine::EnemyKind::kBossWalker, 32, 92.f, bossFrames,
               true, ECSEngine::WeaponTier::kAR, arPick);

    spawnEnemy(112.f, 620.f, ECSEngine::EnemyKind::kPatrol, 10, 48.f, gruntFrames);
    spawnEnemy(136.f, 440.f, ECSEngine::EnemyKind::kBlaster, 12, 48.f, gruntFrames);
    spawnEnemy(144.f, 620.f, ECSEngine::EnemyKind::kPatrol, 12, 48.f, gruntFrames);
    spawnEnemy(160.f, 300.f, ECSEngine::EnemyKind::kBlaster, 12, 48.f, gruntFrames);
    spawnEnemy(168.f, 620.f, ECSEngine::EnemyKind::kPatrol, 12, 48.f, gruntFrames);
    spawnEnemy(175.f, 440.f, ECSEngine::EnemyKind::kBlaster, 14, 48.f, gruntFrames);
    spawnEnemy(184.f, 620.f, ECSEngine::EnemyKind::kBlaster, 14, 48.f, gruntFrames);
    spawnEnemy(192.f, 440.f, ECSEngine::EnemyKind::kBlaster, 14, 48.f, gruntFrames);
    spawnEnemy(206.f, 580.f, ECSEngine::EnemyKind::kBossTurret, 54, 98.f, turretFrames,
               true, ECSEngine::WeaponTier::kMG, mgPick);

    spawnEnemy(222.f, 620.f, ECSEngine::EnemyKind::kPatrol, 14, 52.f, gruntFrames);
    spawnEnemy(229.f, 620.f, ECSEngine::EnemyKind::kBlaster, 14, 52.f, gruntFrames);
    spawnEnemy(244.f, 620.f, ECSEngine::EnemyKind::kBlaster, 14, 52.f, gruntFrames);
    spawnEnemy(264.f, 440.f, ECSEngine::EnemyKind::kBlaster, 16, 52.f, gruntFrames);
    spawnEnemy(270.f, 620.f, ECSEngine::EnemyKind::kPatrol, 16, 52.f, gruntFrames);
    spawnEnemy(275.f, 300.f, ECSEngine::EnemyKind::kBlaster, 16, 52.f, gruntFrames);
    spawnEnemy(285.f, 440.f, ECSEngine::EnemyKind::kBlaster, 16, 52.f, gruntFrames);
    spawnEnemy(295.f, 620.f, ECSEngine::EnemyKind::kPatrol, 18, 52.f, gruntFrames);
    spawnEnemy(302.f, 620.f, ECSEngine::EnemyKind::kBlaster, 18, 52.f, gruntFrames);
    spawnEnemy(314.f, 580.f, ECSEngine::EnemyKind::kBossWalker, 74, 102.f, bossFrames,
               true, ECSEngine::WeaponTier::kMG, mgPick);

    spawnEnemy(332.f, 440.f, ECSEngine::EnemyKind::kBlaster, 18, 52.f, gruntFrames);
    spawnEnemy(338.f, 620.f, ECSEngine::EnemyKind::kPatrol, 18, 52.f, gruntFrames);
    spawnEnemy(351.f, 300.f, ECSEngine::EnemyKind::kBlaster, 18, 52.f, gruntFrames);
    spawnEnemy(356.f, 620.f, ECSEngine::EnemyKind::kBlaster, 20, 52.f, gruntFrames);
    spawnEnemy(376.f, 440.f, ECSEngine::EnemyKind::kBlaster, 20, 52.f, gruntFrames);
    spawnEnemy(383.f, 620.f, ECSEngine::EnemyKind::kPatrol, 20, 52.f, gruntFrames);
    spawnEnemy(398.f, 560.f, ECSEngine::EnemyKind::kBossCommand, 110, 118.f, bossFrames);

    EntityID ship = em.CreateEntity("rescue");
    Point2D shipLoc(413.f * 64.f, 544.f);
    em.AddComponent(ship, ECSEngine::LocationComponent{shipLoc});
    em.AddComponent(ship, MakeBox(shipLoc, {{0.f, 0.f}, 140.f, 160.f}, false));
    em.AddComponent(ship, ECSEngine::SpriteComponent{shipSpr, {{0.f, 0.f}, 140.f, 160.f}, true, 1});
    em.AddComponent(ship, ECSEngine::RescueComponent{true});

    auto loadRow = [&](int row, int count) {
        std::vector<SpriteID> ids;
        for (int c = 0; c < count; ++c) {
            ids.push_back(sp.RegisterTexture(
                gPath + "soldier_sheet.png",
                {{static_cast<float>(c) * 40.f, static_cast<float>(row) * 32.f}, 40.f, 32.f}));
        }
        return ids;
    };
    ECSEngine::WeaponComponent wep;
    wep.bulletSprite = bulletSpr;
    wep.idleFrames = loadRow(0, 2);
    wep.runFrames = loadRow(1, 6);
    wep.shootFrames = loadRow(2, 4);
    wep.jumpFrames = loadRow(3, 1);

    Point2D pStart(200.f, 600.f);
    EntityID player = em.CreateEntity("player");
    em.AddComponent(player, ECSEngine::LocationComponent{pStart});
    em.AddComponent(player, ECSEngine::MovementComponent{0.f, 0.f});
    em.AddComponent(player, ECSEngine::GravityComponent{{0.f, 1.f}});
    em.AddComponent(player, ECSEngine::InputComponent{player});
    em.AddComponent(player, ECSEngine::RespawnComponent{pStart});
    em.AddComponent(player, ECSEngine::HealthComponent{10});
    em.AddComponent(player, MakeBox(pStart, {{24.f, 4.f}, 24.f, 58.f}, false));
    ECSEngine::SpriteComponent pSpr(wep.idleFrames[0], {{0.f, 0.f}, 80.f, 64.f}, true, 1);
    pSpr.SetAnim(wep.idleFrames, 18);
    em.AddComponent(player, pSpr);
    em.AddComponent(player, wep);

    sf::Image scorePanel = MakeBorderedPanel(85u, 22u);
    DrawPixelText(scorePanel, "SCORE", 6u, 7u, sf::Color(255, 235, 210, 255));
    SpriteID scoreBgSpr = sp.RegisterImage("__hud_score_bg", scorePanel);
    EntityID scoreBg = em.CreateEntity("score_bg");
    em.AddComponent(scoreBg, ECSEngine::SpriteComponent{scoreBgSpr, {{12.f, 12.f}, 170.f, 44.f}, false, 4});

    ECSEngine::ScoreComponent score(0);
    for (int i = 0; i < 10; ++i) {
        sf::Image dImg({7u, 9u}, sf::Color::Transparent);
        DrawGlyph(dImg, static_cast<char>('0' + i), 1u, 1u, sf::Color(140, 230, 255, 255));
        score.digitTextureID[i] = sp.RegisterImage("__hud_digit_" + std::to_string(i), dImg);
    }
    for (int i = 0; i < 3; ++i) {
        score.digitID[i] = em.CreateEntity("digit");
        em.AddComponent(score.digitID[i], ECSEngine::LocationComponent{100.f + static_cast<float>(i) * 18.f, 24.f});
        em.AddComponent(score.digitID[i], ECSEngine::SpriteComponent{
                                              score.digitTextureID[0], {{0.f, 0.f}, 14.f, 18.f}, false, 5});
    }
    em.AddComponent(em.CreateEntity("score"), score);

    sf::Image statusPanel = MakeBorderedPanel(131u, 37u);
    DrawPixelText(statusPanel, "HP", 5u, 4u, sf::Color(255, 235, 210, 255));
    DrawPixelText(statusPanel, "GUN", 5u, 15u, sf::Color(255, 235, 210, 255));
    DrawPixelText(statusPanel, "STRIKE", 5u, 26u, sf::Color(255, 235, 210, 255));
    for (unsigned int ry : {5u, 16u, 27u}) {
        for (unsigned int y = ry; y < ry + 6u; ++y) {
            for (unsigned int x = 46u; x < 126u; ++x) {
                statusPanel.setPixel({x, y}, sf::Color(45, 32, 42, 235));
            }
        }
    }
    SpriteID statusBgSpr = sp.RegisterImage("__hud_status_bg", statusPanel);
    EntityID hpBg = em.CreateEntity("hp_bg");
    em.AddComponent(hpBg, ECSEngine::SpriteComponent{statusBgSpr, {{win.width - 274.f, 12.f}, 262.f, 74.f}, false, 4});

    EntityID hpBar = em.CreateEntity("hp_bar");
    em.AddComponent(hpBar, ECSEngine::SpriteComponent{pxSpr, {{win.width - 182.f, 22.f}, 160.f, 12.f}, false, 5});
    em.AddComponent(hpBar, ECSEngine::HudBarComponent{0});

    EntityID wepBar = em.CreateEntity("wep_bar");
    em.AddComponent(wepBar, ECSEngine::SpriteComponent{pxSpr, {{win.width - 182.f, 44.f}, 53.33f, 12.f}, false, 5});
    em.AddComponent(wepBar, ECSEngine::HudBarComponent{1});

    EntityID airBar = em.CreateEntity("air_bar");
    em.AddComponent(airBar, ECSEngine::SpriteComponent{pxSpr, {{win.width - 182.f, 66.f}, 0.f, 12.f}, false, 5});
    em.AddComponent(airBar, ECSEngine::HudBarComponent{2});

    ECSEngine::CameraComponent cam;
    cam.position = {win.width * 0.5f, win.height * 0.5f};
    cam.worldUnitsPerPixel = 1.f;
    cam.hardExclusion = {{0.1f * win.width, 0.f}, 0.8f * win.width, win.height};
    cam.softExclusion = {{0.3f * win.width, 0.f}, 0.4f * win.width, win.height};
    cam.speed = 0.1f;
    EntityID camEnt = em.CreateEntity("camera");
    em.AddComponent(camEnt, cam);
    em.AddComponent(camEnt, ECSEngine::CameraFollower{player});

    auto pushPause = [](EngineV* eng) {
        eng->AddScene(BuildOverlay(
            eng, "ui_pause.png", true,
            [](EngineV* e) { e->PopScene(); },
            [](EngineV* e) { e->ClearScenes(); e->AddScene(BuildMainMenu(e)); }));
    };

    std::weak_ptr<ECSEngine::SceneView<COMPONENTS>> weakScene = scene;
    auto onEnd = [weakScene](EngineV* eng, bool won) {
        auto onConfirm = [weakScene, won](EngineV* e) {
            if (won) {
                e->ClearScenes();
                LaunchGameplay(e);
                return;
            }
            auto sc = weakScene.lock();
            if (!sc) {
                e->ClearScenes();
                LaunchGameplay(e);
                return;
            }
            auto& em = sc->GetEntityManager();
            Point2D spawnPoint{200.f, 600.f};
            for (EntityID id = 0; id < em.Size(); ++id) {
                if (!em.IsValid(id)) continue;
                if (em.HasComponent<ECSEngine::ProjectileComponent>(id)) {
                    em.RemoveEntity(id);
                    continue;
                }
                if (!em.HasComponent<ECSEngine::InputComponent>(id)) continue;
                auto& inp = em.GetComponent<ECSEngine::InputComponent>(id);
                inp.keydown.reset();
                inp.lastKeydown.reset();
                if (em.HasComponent<ECSEngine::RespawnComponent>(id) &&
                    em.HasComponent<ECSEngine::LocationComponent>(id)) {
                    spawnPoint = em.GetComponent<ECSEngine::RespawnComponent>(id).loc;
                    em.GetComponent<ECSEngine::LocationComponent>(id).loc = spawnPoint;
                    if (em.HasComponent<ECSEngine::CollisionComponent>(id)) {
                        auto& col = em.GetComponent<ECSEngine::CollisionComponent>(id);
                        col.previousCollisionBox = {{spawnPoint.x + col.collisionBox.topLeft.x,
                                                     spawnPoint.y + col.collisionBox.topLeft.y},
                                                    col.collisionBox.width, col.collisionBox.height};
                    }
                }
                if (em.HasComponent<ECSEngine::MovementComponent>(id)) {
                    em.GetComponent<ECSEngine::MovementComponent>(id).velocity = {0.f, 0.f};
                }
                if (em.HasComponent<ECSEngine::HealthComponent>(id)) {
                    auto& h = em.GetComponent<ECSEngine::HealthComponent>(id);
                    h.hp = h.maxHp;
                    h.invulnTimer = 45;
                    h.hitFlashTimer = 0;
                }
                if (em.HasComponent<ECSEngine::WeaponComponent>(id)) {
                    em.GetComponent<ECSEngine::WeaponComponent>(id).killStreak = 0;
                }
                if (em.HasComponent<ECSEngine::SpriteComponent>(id)) {
                    em.GetComponent<ECSEngine::SpriteComponent>(id).shaderName.clear();
                }
            }
            float halfW = sc->GetWindowManager().GetWindowBounds().width * 0.5f;
            for (const auto& ent : em) {
                if (em.HasComponent<ECSEngine::CameraComponent>(ent.GetID())) {
                    em.GetComponent<ECSEngine::CameraComponent>(ent.GetID()).position.x =
                        std::max(spawnPoint.x, halfW);
                }
            }
            e->PopScene();
        };
        eng->AddScene(BuildOverlay(
            eng, won ? "ui_win.png" : "ui_gameover.png", true,
            onConfirm,
            [](EngineV* e) { e->ClearScenes(); e->AddScene(BuildMainMenu(e)); }));
    };

    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<ECSEngine::ProcessEventsSystem<COMPONENTS>>(pushPause));
    sm.AddSystem(std::make_unique<ECSEngine::CollisionLateSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::InputSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::EnemyAISystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::GravitySystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::MovementSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CombatCollisionSystem<COMPONENTS>>(
        pxSpr, airstrikeSprites, eShotFrames[2], onEnd));
    sm.AddSystem(std::make_unique<ECSEngine::GameStatusSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::AnimationSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::ScoreSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::CameraSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::SpriteSystem<COMPONENTS>>());
    sm.AddSystem(std::make_unique<ECSEngine::DebugDrawSystem<COMPONENTS>>());

    engine->AddScene(scene);
}

static ScenePtr BuildMainMenu(EngineV* engine) {
    auto menu = BuildOverlay(
        engine, "ui_menu.png", false,
        [](EngineV* e) { e->ClearScenes(); LaunchGameplay(e); },
        [](EngineV* e) { e->ClearScenes(); });
    menu->GetShaderManager().RegisterShader(gPath + "shaders/heat_haze.frag", "heat_haze");
    Rect win = menu->GetWindowManager().GetWindowBounds();
    AddParallax(menu, win.height);
    return menu;
}

int main(int argc, char* argv[]) {
    if (argc >= 3 && std::string(argv[1]) == "-path") gPath = argv[2];

    Engine engine(1024, 768, "Desolate Space");
    auto& sfx = engine.GetSoundManager();
    sfx.RegisterSound(gPath + "sfx_jump.ogg", "jump");
    sfx.RegisterSound(gPath + "sfx_bump.ogg", "land");
    sfx.RegisterSound(gPath + "sfx_bump.ogg", "wall");
    sfx.RegisterSound(gPath + "sfx_coin.ogg", "star");
    sfx.RegisterSound(gPath + "laserSmall_000.ogg", "pistol");
    sfx.RegisterSound(gPath + "laserSmall_002.ogg", "ar");
    sfx.RegisterSound(gPath + "laserLarge_000.ogg", "mg");
    sfx.RegisterSound(gPath + "explosionCrunch_000.ogg", "explode");
    sfx.RegisterSound(gPath + "forceField_000.ogg", "pickup");

    engine.AddScene(BuildMainMenu(&engine));
    engine.Run();
    return 0;
}
