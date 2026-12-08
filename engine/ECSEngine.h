#pragma once

#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Scene.h"
#include "SoundManager.h"
#include "WindowManager.h"
#include <SFML/Graphics.hpp>

namespace ECSEngine {

template <typename... Components>
class EngineView {
public:
    virtual ~EngineView() = default;
    virtual SoundManager& GetSoundManager() = 0;
    virtual WindowManager& GetWindowManager() = 0;
    virtual std::shared_ptr<SceneView<Components...>> GetScene() = 0;
    virtual std::shared_ptr<SceneView<Components...>> MakeScene() = 0;
    virtual void AddScene(std::shared_ptr<SceneView<Components...>> scene) = 0;
    virtual void PopScene(size_t count = 1) = 0;
    virtual void ClearScenes() = 0;
    virtual const std::vector<sf::Event>& GetFrameEvents() const = 0;
    virtual float GetElapsedTime() const = 0;
    virtual bool IsDebug() const = 0;
    virtual void ToggleDebug() = 0;
    virtual void ToggleRunning() = 0;
    virtual void RequestStep() = 0;
};

template <typename... Components>
class ECSEngine : public EngineView<Components...> {
public:
    ECSEngine(unsigned int width, unsigned int height, const std::string& name)
        : mWindowManager(width, height, name), mRunning(true), mStep(false), mDebug(false) {
        mWindowManager.GetWindow()->setFramerateLimit(60);
    }
    ~ECSEngine() override = default;

    void Run() {
        auto window = mWindowManager.GetWindow();
        FlushSceneChanges();
        while (window->isOpen() && !mScenes.empty()) {
            mFrameEvents.clear();
            while (const std::optional ev = window->pollEvent()) {
                if (ev->template is<sf::Event::Closed>()) {
                    window->close();
                    return;
                }
                if (const auto* kp = ev->template getIf<sf::Event::KeyPressed>()) {
                    if (kp->scancode == sf::Keyboard::Scancode::F1) ToggleDebug();
                    else if (kp->scancode == sf::Keyboard::Scancode::F2) ToggleRunning();
                    else if (kp->scancode == sf::Keyboard::Scancode::F3) RequestStep();
                }
                mFrameEvents.push_back(*ev);
            }

            size_t drawStart = mScenes.size() - 1;
            while (drawStart > 0 && mScenes[drawStart]->DrawsBelow()) --drawStart;

            size_t updateStart = mScenes.size() - 1;
            while (updateStart > 0 && !mScenes[updateStart]->PausesBelow()) --updateStart;

            window->clear(sf::Color(28, 12, 16));

            std::vector<size_t> finished;
            for (size_t i = std::min(drawStart, updateStart); i < mScenes.size(); ++i) {
                bool canUpdate = (i >= updateStart) && (mRunning || mStep);
                bool canDraw = (i >= drawStart);
                if (canUpdate) {
                    if (mScenes[i]->DoOneFrame(this, false) == kSceneDone) {
                        finished.push_back(i);
                    }
                } else if (canDraw) {
                    (void)mScenes[i]->DoOneFrame(this, true);
                }
            }
            mStep = false;
            window->display();

            for (auto it = finished.rbegin(); it != finished.rend(); ++it) {
                if (*it < mScenes.size()) {
                    mScenes.erase(mScenes.begin() + static_cast<std::ptrdiff_t>(*it));
                }
            }
            FlushSceneChanges();
        }
        window->close();
    }

    SoundManager& GetSoundManager() override { return mSoundManager; }
    WindowManager& GetWindowManager() override { return mWindowManager; }
    std::shared_ptr<SceneView<Components...>> GetScene() override { return mScenes.back(); }

    std::shared_ptr<SceneView<Components...>> MakeScene() override {
        auto ptr = new ECSScene<Components...>(mWindowManager);
        return std::shared_ptr<ECSScene<Components...>>(ptr);
    }

    void AddScene(std::shared_ptr<SceneView<Components...>> scene) override {
        mNewScenes.push_back(std::move(scene));
    }
    void PopScene(size_t count = 1) override { mPopCount += count; }
    void ClearScenes() override { mClearAll = true; }
    const std::vector<sf::Event>& GetFrameEvents() const override { return mFrameEvents; }
    float GetElapsedTime() const override { return mClock.getElapsedTime().asSeconds(); }
    bool IsDebug() const override { return mDebug; }
    void ToggleDebug() override { mDebug = !mDebug; }
    void ToggleRunning() override { mRunning = !mRunning; }
    void RequestStep() override { mStep = true; }

private:
    // Edited by AI
    void FlushSceneChanges() {
        if (mClearAll) {
            mScenes.clear();
            mPopCount = 0;
            mClearAll = false;
        }
        while (mPopCount > 0 && !mScenes.empty()) {
            mScenes.pop_back();
            --mPopCount;
        }
        for (auto& s : mNewScenes) mScenes.push_back(std::move(s));
        mNewScenes.clear();
    }

    WindowManager mWindowManager;
    SoundManager mSoundManager;
    std::vector<std::shared_ptr<SceneView<Components...>>> mScenes;
    std::vector<std::shared_ptr<SceneView<Components...>>> mNewScenes;
    std::vector<sf::Event> mFrameEvents;
    sf::Clock mClock;
    size_t mPopCount = 0;
    bool mClearAll = false;
    bool mRunning, mStep, mDebug;
};

}
