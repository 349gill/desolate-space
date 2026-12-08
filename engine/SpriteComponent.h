#pragma once

#include <string>
#include <vector>
#include <SFML/Graphics/Color.hpp>

#include "MathUtil.h"
#include "SpriteManager.h"

namespace ECSEngine {

struct SpriteComponent {
    SpriteID textureID = 0;
    Rect bounds{};
    bool worldSpace = true;
    int layer = 0;
    float parallax = 1.f;
    std::string shaderName;
    bool flipX = false;
    bool rotate90 = false;
    bool tileHorizontal = false;
    sf::Color tint = sf::Color::White;

    std::vector<SpriteID> frames;
    int frameDelay = 6;
    int frameTimer = 0;
    size_t currentFrame = 0;
    bool loop = true;

    SpriteComponent() = default;
    SpriteComponent(SpriteID id, Rect bound, bool world, int lyr = 0, float par = 1.f,
                    std::string shader = "")
        : textureID(id), bounds(bound), worldSpace(world), layer(lyr), parallax(par),
          shaderName(std::move(shader)) {}

    void SetAnim(const std::vector<SpriteID>& newFrames, int delay = 6, bool shouldLoop = true) {
        if (frames == newFrames) return;
        frames = newFrames;
        frameDelay = delay;
        frameTimer = 0;
        currentFrame = 0;
        loop = shouldLoop;
        if (!frames.empty()) textureID = frames[0];
    }
};

}
