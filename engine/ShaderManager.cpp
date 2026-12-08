#include "ShaderManager.h"
#include <stdexcept>

namespace ECSEngine {

void ShaderManager::RegisterShader(const std::string& shaderPath, const std::string& shaderName) {
    if (!sf::Shader::isAvailable()) return;
    if (mShaders.find(shaderName) != mShaders.end()) return;
    auto [it, inserted] = mShaders.try_emplace(shaderName);
    if (!inserted || !it->second.loadFromFile(shaderPath, sf::Shader::Type::Fragment)) {
        mShaders.erase(it);
        throw std::runtime_error("Failed to load shader: " + shaderPath);
    }
}

sf::Shader* ShaderManager::GetShader(const std::string& shaderName) {
    if (shaderName.empty() || !sf::Shader::isAvailable()) return nullptr;
    auto it = mShaders.find(shaderName);
    if (it == mShaders.end()) {
        throw std::out_of_range("Unknown shader: " + shaderName);
    }
    return &it->second;
}

}
