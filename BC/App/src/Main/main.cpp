#include <array>
#include <cstdint>
#include <cstring>
#include <exception>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <utility>

//Makes entry available in dll
#define APP_API extern "C" __declspec(dllexport)

import vulkan;
import Logger;
import PresentationBridge;
import Editor;
import VulkanApp;
import VkScene;
import RenderComponent;
import MultiMesh;
import Player;
import MonkeyCarrousel;
import RendererController;
import FatMonkey;

/// Host callbacks of PresentationBridge::Handlers, as C function pointers.
struct EngineHostCallbacks {
    void* userData;
    void (*onTargetsCreated)(void* userData, const EngineTargetSet* targets);
    void (*onTargetsDestroyed)(void* userData);
    void (*onPresent)(void* userData, uint32_t slotIndex);
    void (*onError)(void* userData, const char* message);
    void (*onRendererStateUpdated)(void* userData, const char* newState);
};

/// Host callbacks of EditorChannel::Handlers, as C function pointers.
struct EditorHostCallbacks {
    void* userData;
    void (*onSnapshot)(void* userData, const char* json);
    void (*onCallResult)(void* userData, EditorRequestId requestId, const char* json);
};

/// @return handlers calling the set callbacks with c.userData; a null callback stays an empty handler.
PresentationBridge::Handlers toHandlers(const EngineHostCallbacks& c) {
    void* const                  userData = c.userData;
    PresentationBridge::Handlers handlers;
    if (c.onTargetsCreated)
        handlers.onTargetsCreated = [=](const EngineTargetSet& targets) { c.onTargetsCreated(userData, &targets); };
    if (c.onTargetsDestroyed) handlers.onTargetsDestroyed = [=] { c.onTargetsDestroyed(userData); };
    if (c.onPresent) handlers.onPresent = [=](uint32_t slotIndex) { c.onPresent(userData, slotIndex); };
    if (c.onError) handlers.onError = [=](const std::string& message) { c.onError(userData, message.c_str()); };
    if (c.onRendererStateUpdated)
        handlers.onRendererStateUpdated = [=](const std::string& newState) {
            c.onRendererStateUpdated(userData, newState.c_str());
        };
    return handlers;
}

/// @return handlers calling the set callbacks with c.userData; a null callback stays an empty handler.
EditorChannel::Handlers toHandlers(const EditorHostCallbacks& c) {
    void* const             userData = c.userData;
    EditorChannel::Handlers handlers;
    if (c.onSnapshot) handlers.onSnapshot = [=](const std::string& json) { c.onSnapshot(userData, json.c_str()); };
    if (c.onCallResult)
        handlers.onCallResult = [=](EditorRequestId requestId, const std::string& json) {
            c.onCallResult(userData, requestId, json.c_str());
        };
    return handlers;
}

/// Startup parameters passed across the C ABI into app_start().
struct AppStartConfig {
    const char*         dataRoot;
    uint32_t            width;
    uint32_t            height;
    const uint8_t*      deviceUuid;
    EngineHostCallbacks callbacks;
    EditorHostCallbacks editorCallbacks;
};

/// Running app returned by app_start() and destroyed by app_stop().
struct AppHandle {
    PresentationBridge bridge;
    EditorChannel      editor;
    std::thread        worker;

    AppHandle(const EngineHostCallbacks& callbacks, const EditorHostCallbacks& editorCallbacks)
        : bridge(toHandlers(callbacks)), editor(toHandlers(editorCallbacks)) {}
};

/**
 * Starts the engine and scene on a dedicated native thread.
 * @param config startup paths, initial extent, optional GPU UUID, and host callbacks.
 * @return running app handle.
 */
APP_API AppHandle* app_start(const AppStartConfig* config) {
    if (!config || !config->dataRoot || config->width == 0 || config->height == 0) {
        PresentationBridge::setLastError("app_start: invalid configuration");
        return nullptr;
    }

    try {
        const std::filesystem::path root(reinterpret_cast<const char8_t*>(config->dataRoot));
        const vk::Extent2D initialExtent{config->width, config->height};

        std::array<uint8_t, 16> deviceUuid{};
        const bool hasUuid = config->deviceUuid != nullptr;
        if (hasUuid) std::memcpy(deviceUuid.data(), config->deviceUuid, deviceUuid.size());

        auto handle = std::make_unique<AppHandle>(config->callbacks, config->editorCallbacks);
        AppHandle* raw = handle.get();

        raw->worker = std::thread([raw, root, initialExtent, deviceUuid, hasUuid] {
            try {
                LapTimer timer("Engine startup");
                VulkanApp app;
                const std::span<const uint8_t> uuid =
                    hasUuid ? std::span<const uint8_t>{deviceUuid} : std::span<const uint8_t>{};
                app.init(raw->bridge, initialExtent, root, uuid);
                timer.lap("VulkanApp::init");
                app.notifyAppStateUpdate("Loading scene...");
                const std::filesystem::path modelPath = root / "Assets" / "BistroInterior.pmma";
                std::shared_ptr<MultiMesh> model = app.getLoader().loadModel(modelPath);
                if (!model) {
                    raw->bridge.notifyError("failed to load " + modelPath.string());
                    return;
                }
                timer.lap("loading BistroInterior.pmma");
                app.notifyAppStateUpdate("Creating objects");
                //Setup callback applying properties changed in the avalonia
                app.setBeforeFrameHandler([raw](Scene& scene) { raw->editor.applyPending(scene); });

                RendererController& rendererController =
                    app.getScene().CreateObjectInScene<RendererController>(app.getRenderer());

                auto& sceneObject = app.getScene().CreateObjectInScene<Object>();
                sceneObject.addComponent(RenderComponent(model));

                Player& player = app.getScene().CreateObjectInScene<Player>();
                player.getMovement().setSpeed(1);

                const std::filesystem::path monkeyPath = root / "Assets" / "HairyBall.pmma";
                std::shared_ptr<MultiMesh> monkeyMesh = app.getLoader().loadModel(monkeyPath);
                if (!monkeyMesh) {
                    raw->bridge.notifyError("failed to load " + monkeyPath.string());
                    return;
                }
                auto& monkey = app.getScene().CreateObjectInScene<FatMonkey>(monkeyMesh);
                timer.lap("creating objects and loading FatMonkey.pmma");

                app.notifyAppStateUpdate("Running");
                app.run();
            } catch (const std::exception& e) {
                raw->bridge.notifyError(e.what());
            } catch (...) {
                raw->bridge.notifyError("unknown exception");
            }
        });

        return handle.release();
    } catch (const std::exception& e) {
        PresentationBridge::setLastError(e.what());
    } catch (...) {
        PresentationBridge::setLastError("unknown exception");
    }
    return nullptr;
}

/// Stops the render thread and destroys app.
APP_API void app_stop(AppHandle* app) {
    if (!app) return;
    try {
        app->bridge.requestStop();
        if (app->worker.joinable()) app->worker.join();
        delete app;
    } catch (...) {
    }
}

/// @return the bridge the engine_* functions take; valid until app_stop().
APP_API PresentationBridge* app_bridge(AppHandle* app) {
    return app ? &app->bridge : nullptr;
}

/// @return the channel the editor_* functions take; valid until app_stop().
APP_API EditorChannel* app_editor(AppHandle* app) {
    return app ? &app->editor : nullptr;
}
