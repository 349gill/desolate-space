#pragma once

#include "EntityManager.h"
#include "ShaderManager.h"
#include "SpriteManager.h"
#include "SystemManager.h"
#include "WindowManager.h"

namespace ECSEngine {

enum tSceneReturn { kSceneContinue, kSceneDone };

template <typename... Components>
class SceneView {
public:
    virtual ~SceneView() = default;
    virtual EntityManager<Components...>& GetEntityManager() = 0;
    virtual WindowManager& GetWindowManager() = 0;
    virtual SystemManager<Components...>& GetSystemManager() = 0;
    virtual SpriteManager& GetSpriteManager() = 0;
    virtual ShaderManager& GetShaderManager() = 0;
    virtual tSceneReturn DoOneFrame(EngineView<Components...>* engine, bool renderOnly = false) = 0;
    virtual bool PausesBelow() const = 0;
    virtual bool DrawsBelow() const = 0;
    virtual void SetPausesBelow(bool v) = 0;
    virtual void SetDrawsBelow(bool v) = 0;
};

template <typename... Components>
class ECSScene : public SceneView<Components...> {
public:
    EntityManager<Components...>& GetEntityManager() override { return mEntityManager; }
    WindowManager& GetWindowManager() override { return mWindowManager; }
    SystemManager<Components...>& GetSystemManager() override { return mSystemManager; }
    SpriteManager& GetSpriteManager() override { return mSpriteManager; }
    ShaderManager& GetShaderManager() override { return mShaderManager; }

    [[nodiscard]] tSceneReturn DoOneFrame(EngineView<Components...>* engine, bool renderOnly = false) override {
        if (mSystemManager.Run(engine, this, renderOnly) == kExit) {
            return kSceneDone;
        }
        return kSceneContinue;
    }

    bool PausesBelow() const override { return mPausesBelow; }
    bool DrawsBelow() const override { return mDrawsBelow; }
    void SetPausesBelow(bool v) override { mPausesBelow = v; }
    void SetDrawsBelow(bool v) override { mDrawsBelow = v; }

private:
    template <typename... T>
    friend class ECSEngine;

    explicit ECSScene(WindowManager& windowManager)
        : mWindowManager(windowManager.GetWindow()) {}

    EntityManager<Components...> mEntityManager;
    SystemManager<Components...> mSystemManager;
    WindowManager mWindowManager;
    SpriteManager mSpriteManager;
    ShaderManager mShaderManager;
    bool mPausesBelow = true;
    bool mDrawsBelow = false;
};

}
