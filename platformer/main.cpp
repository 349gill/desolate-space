#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include "ECSEngine.h"

// Systems
#include "AnimationSystem.h"
#include "CameraSystem.h"
#include "CollisionLateSystem.h"
#include "CombatSystems.h"
#include "DebugDrawSystem.h"
#include "InputSystem.h"
#include "GravitySystem.h"
#include "ScoreSystem.h"
#include "MovementSystem.h"
#include "OverlayMenuSystem.h"
#include "ProcessEventsSystem.h"
#include "SpriteSystem.h"

// Components
#include "CameraComponent.h"
#include "CollisionComponent.h"
#include "CombatComponents.h"
#include "InputComponent.h"
#include "LocationComponent.h"
#include "ScoreComponent.h"
#include "SpawnComponent.h"
#include "SpriteComponent.h"

namespace E = ECSEngine;

// All ECS Engine Components
#define COMPONENTS \
    E::LocationComponent, E::MovementComponent, E::CollisionComponent, \
    E::SpriteComponent, E::SpawnComponent, E::CameraComponent, E::CameraFollower, \
    E::InputComponent, E::GravityComponent, E::CameraShake, E::ScoreComponent, \
    E::RespawnComponent, E::HealthComponent, E::WeaponComponent, \
    E::ProjectileComponent, E::EnemyComponent, E::PickupComponent, \
    E::ParticleComponent, E::AirstrikeComponent, E::RescueComponent, \
    E::HudBarComponent

using Engine = E::ECSEngine<COMPONENTS>;
using EngineV = E::EngineView<COMPONENTS>;
using ScenePtr = std::shared_ptr<E::SceneView<COMPONENTS>>;

using EM = E::EntityManager<COMPONENTS>;
using E::EntityID;
using E::Point2D;
using E::Rect;
using E::SpriteID;

std::string gPath = "../../assets/";

static ScenePtr BuildMainMenu(EngineV* engine);
static void LaunchGameplay(EngineV* engine);

// Utilities/helpers: AI generated
static E::CollisionComponent MakeBox(Point2D loc, Rect b, bool isStatic, bool dmg = false) {
    E::CollisionComponent c{};
    c.staticEntity = isStatic ? 1 : 0;
    c.doesDamage = dmg ? 1 : 0;
    c.collisionBox = b;
    c.previousCollisionBox = {{loc.x + b.topLeft.x, loc.y + b.topLeft.y}, b.width, b.height};
    return c;
}

// AI generated
static bool InSpans(int col, std::initializer_list<std::pair<int, int>> spans) {
    for (auto [lo, hi] : spans) {
        if (col >= lo && col <= hi) return true;
    }
    return false;
}

// AI generated
static bool InList(int col, std::initializer_list<int> vals) {
    for (int v : vals) {
        if (col == v) return true;
    }
    return false;
}

// AI generated
static std::vector<SpriteID> LoadStrip(E::SpriteManager& sp, const std::string& file, int row, int count, float fw, float fh) {
    std::vector<SpriteID> ids;
    ids.reserve(static_cast<size_t>(count));
    for (int c = 0; c < count; ++c) {
        ids.push_back(sp.RegisterTexture(
            gPath + file, {{static_cast<float>(c) * fw, static_cast<float>(row) * fh}, fw, fh}));
    }
    return ids;
}

// Create HUD & Pixel Font, added to sprite atlas at runtime: AI generated
static void DrawGlyph(sf::Image& img, char ch, unsigned int ox, unsigned int oy, sf::Color col) {
    static constexpr struct { char c; std::array<std::uint8_t, 7> r; } kFont[] = {
        {'0',{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}}, {'1',{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
        {'2',{0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}}, {'3',{0x0E,0x11,0x01,0x06,0x01,0x11,0x0E}},
        {'4',{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}}, {'5',{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
        {'6',{0x0E,0x10,0x1E,0x11,0x11,0x11,0x0E}}, {'7',{0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
        {'8',{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}}, {'9',{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
        {'C',{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}}, {'E',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},
        {'G',{0x0E,0x11,0x10,0x13,0x11,0x11,0x0E}}, {'H',{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
        {'I',{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}}, {'K',{0x11,0x12,0x14,0x18,0x14,0x12,0x11}},
        {'N',{0x11,0x19,0x15,0x13,0x11,0x11,0x11}}, {'O',{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},
        {'P',{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}}, {'R',{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
        {'S',{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}}, {'T',{0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
        {'U',{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},
    };

    // AI generated
    for (const auto& g : kFont) {
        if (g.c != ch) continue;
        for (unsigned int y = 0; y < 7; ++y)
            for (unsigned int x = 0; x < 5; ++x)
                if (g.r[y] & (0x10u >> x)) img.setPixel({ox + x, oy + y}, col);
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
    for (unsigned int x = 0; x < w; ++x) 
        { img.setPixel({x, 0u}, border); img.setPixel({x, h - 1u}, border); }
    for (unsigned int y = 0; y < h; ++y) 
        { img.setPixel({0u, y}, border); img.setPixel({w - 1u, y}, border); }
    return img;
}

// Scene Builders
static void AddParallax(ScenePtr& scene, float winH) {
    auto& em = scene->GetEntityManager();
    auto& sp = scene->GetSpriteManager();
    const struct { const char* file; int lyr; float par; const char* sh; } layers[3] = {
        {"rocky-nowater-far.png", -3, 0.12f, "heat_haze"},
        {"rocky-nowater-mid.png", -2, 0.35f, "heat_haze"},
        {"rocky-nowater-close.png", -1, 0.65f, ""},
    };
    for (const auto& l : layers) {
        SpriteID sid = sp.RegisterTexture(gPath + l.file, {{0.f, 0.f}, 0.f, 0.f});
        E::SpriteComponent sc(sid, {{0.f, 0.f}, 0.f, winH}, true, l.lyr, l.par, l.sh);
        
        sc.tileHorizontal = true;
        em.AddComponent(em.CreateEntity(l.file), sc);
    }
}

static ScenePtr BuildOverlay(EngineV* engine, const std::string& panelFile, bool drawsBelow, E::OverlayMenuSystem<COMPONENTS>::Action onOk, E::OverlayMenuSystem<COMPONENTS>::Action onBack) {
    auto sc = engine->MakeScene();

    sc->SetPausesBelow(true);
    sc->SetDrawsBelow(drawsBelow);

    Rect win = sc->GetWindowManager().GetWindowBounds();
    SpriteID panel = sc->GetSpriteManager().RegisterTexture(gPath + panelFile, {{0.f, 0.f}, 0.f, 0.f});

    sc->GetEntityManager().AddComponent(
        sc->GetEntityManager().CreateEntity("panel"),
        E::SpriteComponent{panel, {{(win.width - 520.f) * 0.5f, (win.height - 220.f) * 0.5f}, 520.f, 220.f}, false, 10});

    auto& sm = sc->GetSystemManager();
    sm.AddSystem(std::make_unique<E::OverlayMenuSystem<COMPONENTS>>(std::move(onOk), std::move(onBack)));
    sm.AddSystem(std::make_unique<E::SpriteSystem<COMPONENTS>>());
    return sc;
}

// Gameplay layer: Enemies, HUD, Respawn
static void BuildLevel(EM& em, SpriteID ground, SpriteID wall, SpriteID plat, SpriteID spike) {
    auto place = [&](float x, float y, SpriteID tid, bool isSpike = false) {
        EntityID e = em.CreateEntity("tile");
        em.AddComponent(e, E::LocationComponent{x, y});
        em.AddComponent(e, E::SpriteComponent{tid, {{0.f, 0.f}, 64.f, 64.f}, true, 0});
        em.AddComponent(e, MakeBox({x, y}, {{0.f, 0.f}, 64.f, 64.f}, true, isSpike));
    };

    // AI generated
    for (int col = 0; col < 420; ++col) {
        float x = static_cast<float>(col) * 64.f;
        bool dashGap = InSpans(col, {{120,125}, {235,240}, {248,253}, {362,367}});
        bool spikePit = InSpans(col, {{14,15}, {38,41}, {53,55}, {73,75}, {148,150}, {179,181}, {196,198}, {256,260}, {289,291}, {324,327}, {387,390}});
        place(x, 704.f, (dashGap || spikePit) ? spike : ground, dashGap || spikePit);
        if (dashGap) place(x, 512.f, wall);

        if (col == 0 || col == 419)
            for (int r = 0; r < 11; ++r) place(x, static_cast<float>(r) * 64.f, wall);
        if (InList(col, {24, 87, 154, 344}))
            for (int r = 4; r <= 8; ++r) place(x, static_cast<float>(r) * 64.f, wall);
        if (InList(col, {27, 90, 157, 347}))
            for (int r = 4; r <= 10; ++r) place(x, static_cast<float>(r) * 64.f, wall);

        if (InSpans(col, {{39,40}, {73,74}, {116,118}, {257,259}, {325,326}, {388,389}}))
            place(x, 576.f, plat);
        if (InSpans(col, {{8,15}, {32,36}, {46,52}, {66,72}, {79,84}, {108,114}, {134,140}, {143,147},
                          {172,179}, {188,194}, {220,226}, {262,269}, {282,289}, {294,300}, {330,336},
                          {355,360}, {374,381}}))
            place(x, 512.f, plat);
        if (InSpans(col, {{17,22}, {28,33}, {56,62}, {70,75}, {138,143}, {158,164}, {178,184},
                          {226,232}, {272,278}, {290,296}, {334,339}, {348,354}, {378,384}}))
            place(x, 384.f, plat);

        if (InList(col, {13, 50, 111, 139, 190, 267, 297, 379})) place(x, 448.f, spike, true);
        if (InList(col, {59, 181, 229, 336})) place(x, 320.f, spike, true);
    }
}

// AI generated
static void SpawnEnemies(EM& em, const std::vector<SpriteID>& grunt, const std::vector<SpriteID>& turret, const std::vector<SpriteID>& boss, SpriteID eShot, SpriteID arPick, SpriteID mgPick) {
    using K = E::EnemyKind;
    using W = E::WeaponTier;
    struct Def { float col, y; K kind; int hp; float sz; int anim; bool drop = false; W dropW = W::kAR; SpriteID dropS = 0; };

    const Def defs[] = {
        {11,620,K::kPatrol,6,48,0},  {18,620,K::kPatrol,6,48,0},  {34,620,K::kPatrol,8,48,0},
        {48,440,K::kBlaster,8,48,0}, {58,620,K::kPatrol,8,48,0},  {68,440,K::kBlaster,8,48,0},
        {78,620,K::kPatrol,10,48,0}, {84,620,K::kBlaster,10,48,0},
        {96,580,K::kBossWalker,32,92,2,true,W::kAR,arPick},

        {112,620,K::kPatrol,10,48,0}, {136,440,K::kBlaster,12,48,0}, {144,620,K::kPatrol,12,48,0},
        {160,300,K::kBlaster,12,48,0},{168,620,K::kPatrol,12,48,0},  {175,440,K::kBlaster,14,48,0},
        {184,620,K::kBlaster,14,48,0},{192,440,K::kBlaster,14,48,0},
        {206,580,K::kBossTurret,54,98,1,true,W::kMG,mgPick},

        {222,620,K::kPatrol,14,52,0}, {229,620,K::kBlaster,14,52,0}, {244,620,K::kBlaster,14,52,0},
        {264,440,K::kBlaster,16,52,0},{270,620,K::kPatrol,16,52,0},  {275,300,K::kBlaster,16,52,0},
        {285,440,K::kBlaster,16,52,0},{295,620,K::kPatrol,18,52,0},  {302,620,K::kBlaster,18,52,0},
        {314,580,K::kBossWalker,74,102,2,true,W::kMG,mgPick},

        {332,440,K::kBlaster,18,52,0},{338,620,K::kPatrol,18,52,0},  {351,300,K::kBlaster,18,52,0},
        {356,620,K::kBlaster,20,52,0},{376,440,K::kBlaster,20,52,0}, {383,620,K::kPatrol,20,52,0},
        {398,560,K::kBossCommand,110,118,2},
    };

    const std::vector<SpriteID>* anims[3] = {&grunt, &turret, &boss};
    for (const auto& d : defs) {
        Point2D loc(d.col * 64.f, d.y);
        EntityID e = em.CreateEntity("enemy");
        
        em.AddComponent(e, E::LocationComponent{loc});
        em.AddComponent(e, E::MovementComponent{0.f, 0.f});
        em.AddComponent(e, E::GravityComponent{{0.f, 1.f}});
        em.AddComponent(e, MakeBox(loc, {{4.f, 4.f}, d.sz - 8.f, d.sz - 4.f}, false));

        const auto& fr = *anims[d.anim];
        E::SpriteComponent spr(fr[0], {{0.f, 0.f}, d.sz, d.sz}, true, 1);
        spr.SetAnim(fr, 10);
        em.AddComponent(e, spr);
        em.AddComponent(e, E::HealthComponent{d.hp});

        E::EnemyComponent ai{};
        ai.kind = d.kind;
        ai.homeX = loc.x;
        ai.bulletSprite = eShot;
        ai.dropsWeapon = d.drop;
        ai.dropWeapon = d.dropW;
        ai.pickupSprite = d.dropS;
        ai.scoreValue = d.drop ? 50 : (d.kind == K::kBossCommand ? 100 : 10);
        em.AddComponent(e, ai);
    }
}

static void BuildHUD(EM& em, E::SpriteManager& sp, SpriteID pxSpr, float winW) {
    // Score Panel
    sf::Image scorePanel = MakeBorderedPanel(85u, 22u);
    DrawPixelText(scorePanel, "SCORE", 6u, 7u, sf::Color(255, 235, 210, 255));
    em.AddComponent(em.CreateEntity("score_bg"),
                    E::SpriteComponent{sp.RegisterImage("__hud_score_bg", scorePanel), {{12.f, 12.f}, 170.f, 44.f}, false, 4});

    E::ScoreComponent score(0);
    for (int i = 0; i < 10; ++i) {
        sf::Image dImg({7u, 9u}, sf::Color::Transparent);
        DrawGlyph(dImg, static_cast<char>('0' + i), 1u, 1u, sf::Color(140, 230, 255, 255));
        score.digitTextureID[i] = sp.RegisterImage("__hud_digit_" + std::to_string(i), dImg);
    }
    for (int i = 0; i < 3; ++i) {
        score.digitID[i] = em.CreateEntity("digit");
        em.AddComponent(score.digitID[i], E::LocationComponent{100.f + static_cast<float>(i) * 18.f, 24.f});
        em.AddComponent(score.digitID[i], E::SpriteComponent{score.digitTextureID[0], {{0.f, 0.f}, 14.f, 18.f}, false, 5});
    }
    em.AddComponent(em.CreateEntity("score"), score);

    sf::Image statusPanel = MakeBorderedPanel(131u, 37u);
    DrawPixelText(statusPanel, "HP", 5u, 4u, sf::Color(255, 235, 210, 255)); // HP
    DrawPixelText(statusPanel, "GUN", 5u, 15u, sf::Color(255, 235, 210, 255)); // Gun strength
    DrawPixelText(statusPanel, "STRIKE", 5u, 26u, sf::Color(255, 235, 210, 255)); // Air strike meter

    for (unsigned int ry : {5u, 16u, 27u})
        for (unsigned int y = ry; y < ry + 6u; ++y)
            for (unsigned int x = 46u; x < 126u; ++x)
                statusPanel.setPixel({x, y}, sf::Color(45, 32, 42, 235));

    em.AddComponent(em.CreateEntity("hp_bg"), E::SpriteComponent{sp.RegisterImage("__hud_status_bg", statusPanel), {{winW - 274.f, 12.f}, 262.f, 74.f}, false, 4});

    const struct { const char* name; float y, w; int type; } bars[3] = {
        {"hp_bar", 22.f, 160.f, 0}, {"wep_bar", 44.f, 53.33f, 1}, {"air_bar", 66.f, 0.f, 2},
    };
    for (const auto& b : bars) {
        EntityID e = em.CreateEntity(b.name);
        em.AddComponent(e, E::SpriteComponent{pxSpr, {{winW - 182.f, b.y}, b.w, 12.f}, false, 5});
        em.AddComponent(e, E::HudBarComponent{b.type});
    }
}

// Edited by AI
static void RespawnAtCheckpoint(ScenePtr& sc) {
    auto& em = sc->GetEntityManager();
    Point2D spawn{200.f, 600.f};
    for (EntityID id = 0; id < em.Size(); ++id) {
        if (!em.IsValid(id)) continue;

        if (em.HasComponent<E::ProjectileComponent>(id)) { em.RemoveEntity(id); continue; }
        if (!em.HasComponent<E::InputComponent>(id)) continue;

        auto& inp = em.GetComponent<E::InputComponent>(id);
        inp.keydown.reset();
        inp.lastKeydown.reset();

        if (em.HasComponent<E::RespawnComponent>(id) && em.HasComponent<E::LocationComponent>(id)) {
            spawn = em.GetComponent<E::RespawnComponent>(id).loc;
            em.GetComponent<E::LocationComponent>(id).loc = spawn;
            if (em.HasComponent<E::CollisionComponent>(id)) {
                auto& col = em.GetComponent<E::CollisionComponent>(id);
                col.previousCollisionBox = {{spawn.x + col.collisionBox.topLeft.x, spawn.y + col.collisionBox.topLeft.y}, col.collisionBox.width, col.collisionBox.height};
            }
        }
        if (em.HasComponent<E::MovementComponent>(id)) em.GetComponent<E::MovementComponent>(id).velocity = {0.f, 0.f};
        if (em.HasComponent<E::HealthComponent>(id)) {
            auto& h = em.GetComponent<E::HealthComponent>(id);
            h.hp = h.maxHp; h.invulnTimer = 45; h.hitFlashTimer = 0;
        }
        if (em.HasComponent<E::WeaponComponent>(id)) em.GetComponent<E::WeaponComponent>(id).killStreak = 0;
        if (em.HasComponent<E::SpriteComponent>(id)) em.GetComponent<E::SpriteComponent>(id).shaderName.clear();
    }

    float halfW = sc->GetWindowManager().GetWindowBounds().width * 0.5f;
    for (const auto& ent : em) {
        if (em.HasComponent<E::CameraComponent>(ent.GetID()))
            em.GetComponent<E::CameraComponent>(ent.GetID()).position.x = std::max(spawn.x, halfW);
    }
}

static void LaunchGameplay(EngineV* engine) {
    auto scene = engine->MakeScene();
    scene->SetPausesBelow(true);
    scene->SetDrawsBelow(false);

    auto& em = scene->GetEntityManager();
    auto& sp = scene->GetSpriteManager();
    auto& sh = scene->GetShaderManager();
    Rect win = scene->GetWindowManager().GetWindowBounds();

    // Parallax and shaders
    sh.RegisterShader(gPath + "shaders/hit_flash.frag", "hit_flash");
    sh.RegisterShader(gPath + "shaders/heat_haze.frag", "heat_haze");
    AddParallax(scene, win.height);

    // Create sprite atlas
    auto tiles = LoadStrip(sp, "mars_tiles.png", 0, 4, 32.f, 32.f);
    auto gruntFrames  = LoadStrip(sp, "enemies.png", 0, 3, 48.f, 48.f);
    auto turretFrames = LoadStrip(sp, "enemies.png", 1, 3, 48.f, 48.f);
    auto eShotFrames  = LoadStrip(sp, "enemies.png", 3, 3, 48.f, 48.f);
    auto bossFrames   = LoadStrip(sp, "enemies.png", 4, 4, 48.f, 48.f);

    SpriteID shipsFull = sp.RegisterTexture(gPath + "ships.png", {{0.f, 0.f}, 0.f, 0.f});
    auto shipSz = sp.GetRect(shipsFull).size;
    float shipW = static_cast<float>(shipSz.x) / 10.f;
    float shipH = static_cast<float>(shipSz.y);

    std::vector<SpriteID> airstrikeSprites;
    for (int col : {0, 5, 6, 9})
        airstrikeSprites.push_back(sp.RegisterTexture(gPath + "ships.png", {{static_cast<float>(col) * shipW, 0.f}, shipW, shipH}));
    SpriteID rescueShipSpr = sp.RegisterTexture(gPath + "ships.png", {{2.f * shipW, 0.f}, shipW, shipH});

    SpriteID bulletSpr = sp.RegisterTexture(gPath + "bullet.png", {{0.f, 0.f}, 0.f, 0.f});
    SpriteID pxSpr     = sp.RegisterTexture(gPath + "white_px.png", {{0.f, 0.f}, 0.f, 0.f});
    SpriteID arPick    = sp.RegisterTexture(gPath + "pickups.png", {{0.f, 0.f}, 32.f, 16.f});
    SpriteID mgPick    = sp.RegisterTexture(gPath + "pickups.png", {{32.f, 0.f}, 32.f, 16.f});

    BuildLevel(em, tiles[0], tiles[1], tiles[2], tiles[3]);
    SpawnEnemies(em, gruntFrames, turretFrames, bossFrames, eShotFrames[1], arPick, mgPick);

    Point2D shipLoc(413.f * 64.f, 544.f);
    EntityID ship = em.CreateEntity("rescue");
    em.AddComponent(ship, E::LocationComponent{shipLoc});
    em.AddComponent(ship, MakeBox(shipLoc, {{0.f, 0.f}, 140.f, 160.f}, false));
    em.AddComponent(ship, E::SpriteComponent{rescueShipSpr, {{0.f, 0.f}, 140.f, 160.f}, true, 1});
    em.AddComponent(ship, E::RescueComponent{true});

    // Player + HUD
    E::WeaponComponent wep;
    wep.bulletSprite = bulletSpr;
    wep.idleFrames  = LoadStrip(sp, "soldier_sheet.png", 0, 2, 40.f, 32.f);
    wep.runFrames   = LoadStrip(sp, "soldier_sheet.png", 1, 6, 40.f, 32.f);
    wep.shootFrames = LoadStrip(sp, "soldier_sheet.png", 2, 4, 40.f, 32.f);
    wep.jumpFrames  = LoadStrip(sp, "soldier_sheet.png", 3, 1, 40.f, 32.f);

    Point2D pStart(200.f, 600.f);
    EntityID player = em.CreateEntity("player");
    em.AddComponent(player, E::LocationComponent{pStart});
    em.AddComponent(player, E::MovementComponent{0.f, 0.f});
    em.AddComponent(player, E::GravityComponent{{0.f, 1.f}});
    em.AddComponent(player, E::InputComponent{player});
    em.AddComponent(player, E::RespawnComponent{pStart});
    em.AddComponent(player, E::HealthComponent{10});
    em.AddComponent(player, MakeBox(pStart, {{24.f, 4.f}, 24.f, 58.f}, false));

    E::SpriteComponent pSpr(wep.idleFrames[0], {{0.f, 0.f}, 80.f, 64.f}, true, 1);
    pSpr.SetAnim(wep.idleFrames, 18);
    em.AddComponent(player, pSpr);
    em.AddComponent(player, wep);

    BuildHUD(em, sp, pxSpr, win.width);

    E::CameraComponent cam;
    cam.position = {win.width * 0.5f, win.height * 0.5f};
    cam.hardExclusion = {{0.1f * win.width, 0.f}, 0.8f * win.width, win.height};
    cam.softExclusion = {{0.3f * win.width, 0.f}, 0.4f * win.width, win.height};
    cam.speed = 0.1f;
    EntityID camEnt = em.CreateEntity("camera");
    em.AddComponent(camEnt, cam);
    em.AddComponent(camEnt, E::CameraFollower{player});

    // Transitions
    auto toMenu = [](EngineV* e) { e->ClearScenes(); e->AddScene(BuildMainMenu(e)); };
    auto pushPause = [toMenu](EngineV* eng) {
        eng->AddScene(BuildOverlay(eng, "ui_pause.png", true, [](EngineV* e) { e->PopScene(); }, toMenu));
    };

    std::weak_ptr<E::SceneView<COMPONENTS>> weakScene = scene;
    auto onEnd = [weakScene, toMenu](EngineV* eng, bool won) {
        auto onConfirm = [weakScene, won](EngineV* e) {
            if (!won) {
                if (auto sc = weakScene.lock()) {
                    RespawnAtCheckpoint(sc);
                    e->PopScene();
                    return;
                }
            }
            e->ClearScenes();
            LaunchGameplay(e);
        };
        eng->AddScene(BuildOverlay(eng, won ? "ui_win.png" : "ui_gameover.png", true, onConfirm, toMenu));
    };

    
    auto& sm = scene->GetSystemManager();
    sm.AddSystem(std::make_unique<E::ProcessEventsSystem<COMPONENTS>>(pushPause)); // Process events
    sm.AddSystem(std::make_unique<E::CollisionLateSystem<COMPONENTS>>()); // Resolve collisions
    sm.AddSystem(std::make_unique<E::InputSystem<COMPONENTS>>()); // Process input
    sm.AddSystem(std::make_unique<E::EnemyAISystem<COMPONENTS>>()); // Enemy AI
    sm.AddSystem(std::make_unique<E::GravitySystem<COMPONENTS>>()); // Gravity
    sm.AddSystem(std::make_unique<E::MovementSystem<COMPONENTS>>()); // Update locations
    sm.AddSystem(std::make_unique<E::CombatCollisionSystem<COMPONENTS>>(pxSpr, airstrikeSprites, eShotFrames[2], onEnd)); // Handle combat
    sm.AddSystem(std::make_unique<E::GameStatusSystem<COMPONENTS>>()); // Check status
    sm.AddSystem(std::make_unique<E::AnimationSystem<COMPONENTS>>()); // Animations
    sm.AddSystem(std::make_unique<E::ScoreSystem<COMPONENTS>>()); // Update score
    sm.AddSystem(std::make_unique<E::CameraSystem<COMPONENTS>>()); // Update camera

    sm.AddSystem(std::make_unique<E::SpriteSystem<COMPONENTS>>());      // Draw
    sm.AddSystem(std::make_unique<E::DebugDrawSystem<COMPONENTS>>());   // Draw (debug)

    engine->AddScene(scene);
}

static ScenePtr BuildMainMenu(EngineV* engine) {
    auto menu = BuildOverlay(
        engine, "ui_menu.png", false,
        [](EngineV* e) { e->ClearScenes(); LaunchGameplay(e); },
        [](EngineV* e) { e->ClearScenes(); });

    // Menu effects
    menu->GetShaderManager().RegisterShader(gPath + "shaders/heat_haze.frag", "heat_haze");

    AddParallax(menu, menu->GetWindowManager().GetWindowBounds().height);
    return menu;
}

int main(int argc, char* argv[]) {
    if (argc >= 3 && std::string(argv[1]) == "-path") gPath = argv[2];

    Engine engine(1024, 768, "Desolate Space");
    auto& sfx = engine.GetSoundManager();

    // Audio files
    const std::pair<const char*, const char*> sounds[] = {
        {"sfx_jump.ogg", "jump"}, {"sfx_bump.ogg", "land"}, {"sfx_bump.ogg", "wall"},
        {"sfx_coin.ogg", "star"}, {"laserSmall_000.ogg", "pistol"}, {"laserSmall_002.ogg", "ar"},
        {"laserLarge_000.ogg", "mg"}, {"explosionCrunch_000.ogg", "explode"}, {"forceField_000.ogg", "pickup"},
    };
    for (auto [file, name] : sounds) 
    sfx.RegisterSound(gPath + file, name);

    engine.AddScene(BuildMainMenu(&engine));
    engine.Run();
    return 0;
}
