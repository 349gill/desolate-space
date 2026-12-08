#include "SpriteManager.h"
#include <algorithm>
#include <stdexcept>

namespace ECSEngine {

static constexpr int kAtlasPad = 2;

SpriteManager::SpriteManager()
    : mAtlasSize(std::min(4096u, sf::Texture::getMaximumSize())),
      mRowMinY(0),
      mRowMaxY(0),
      mColMinX(0) {
    if (!mTexture.resize({mAtlasSize, mAtlasSize})) {
        throw std::runtime_error("Could not create sprite atlas");
    }
    mTexture.setSmooth(false);
}

SpriteID SpriteManager::RegisterImage(const std::string& key, const sf::Image& image) {
    if (auto it = mSpriteMap.find(key); it != mSpriteMap.end()) {
        return it->second;
    }
    int sw = static_cast<int>(image.getSize().x);
    int sh = static_cast<int>(image.getSize().y);
    if (mColMinX + sw + kAtlasPad > static_cast<int>(mAtlasSize)) {
        mColMinX = 0;
        mRowMinY = mRowMaxY + kAtlasPad;
    }
    if (mRowMinY + sh > static_cast<int>(mAtlasSize)) {
        throw std::runtime_error("Sprite atlas capacity exceeded");
    }
    mTexture.update(image, {static_cast<unsigned int>(mColMinX), static_cast<unsigned int>(mRowMinY)});

    sf::IntRect atlasRect({mColMinX, mRowMinY}, {sw, sh});
    mSprites.emplace_back(mTexture, atlasRect);

    SpriteID id = mSprites.size() - 1;
    mSpriteMap.emplace(key, id);
    
    mColMinX += sw + kAtlasPad;
    mRowMaxY = std::max(mRowMaxY, mRowMinY + sh);
    return id;
}

SpriteID SpriteManager::RegisterTexture(const std::string& texturePath, const Rect& sourceRect) {
    int sx = static_cast<int>(sourceRect.topLeft.x);
    int sy = static_cast<int>(sourceRect.topLeft.y);
    int sw = static_cast<int>(sourceRect.width);
    int sh = static_cast<int>(sourceRect.height);

    std::string key = texturePath + ":" + std::to_string(sx) + "," + std::to_string(sy) + "," + std::to_string(sw) + "," + std::to_string(sh);
    if (auto it = mSpriteMap.find(key); it != mSpriteMap.end()) {
        return it->second;
    }

    auto imgIt = mImageCache.find(texturePath);
    if (imgIt == mImageCache.end()) {
        sf::Image img;
        if (!img.loadFromFile(texturePath)) {
            throw std::runtime_error("Could not load texture: " + texturePath);
        }
        imgIt = mImageCache.emplace(texturePath, std::move(img)).first;
    }

    const sf::Image& src = imgIt->second;
    if (sw <= 0 || sh <= 0) {
        sx = 0;
        sy = 0;
        sw = static_cast<int>(src.getSize().x);
        sh = static_cast<int>(src.getSize().y);
    }

    if (mColMinX + sw + kAtlasPad > static_cast<int>(mAtlasSize)) {
        mColMinX = 0;
        mRowMinY = mRowMaxY + kAtlasPad;
    }
    if (mRowMinY + sh > static_cast<int>(mAtlasSize)) {
        throw std::runtime_error("Sprite atlas capacity exceeded");
    }

    sf::Image sub({static_cast<unsigned int>(sw), static_cast<unsigned int>(sh)}, sf::Color::Transparent);
    (void)sub.copy(src, {0u, 0u}, sf::IntRect({sx, sy}, {sw, sh}));
    mTexture.update(sub, {static_cast<unsigned int>(mColMinX), static_cast<unsigned int>(mRowMinY)});

    sf::IntRect atlasRect({mColMinX, mRowMinY}, {sw, sh});
    mSprites.emplace_back(mTexture, atlasRect);
    SpriteID id = mSprites.size() - 1;
    mSpriteMap.emplace(std::move(key), id);

    mColMinX += sw + kAtlasPad;
    mRowMaxY = std::max(mRowMaxY, mRowMinY + sh);
    return id;
}

sf::Sprite& SpriteManager::GetSprite(SpriteID id) { return mSprites.at(id); }
sf::IntRect SpriteManager::GetRect(SpriteID id) const { return mSprites.at(id).getTextureRect(); }

}
