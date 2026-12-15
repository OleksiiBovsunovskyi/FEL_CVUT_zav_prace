module;
#include <cstdint>

#include "ReflectionMacros.h"

export module RendererController;

export import VkScene;
import Renderer;
import Metrics;
import DebugFlags;
import RendererSettings;

/// Counts reported by RendererController::sceneStats().
export struct CLASS() SceneStats {
    PROPERTY() int32_t objects = 0;
};

/**
 * Bridges renderer and avalonia frontend.
 * Controls renderer settings, and allows avalonia receive metrics
 */
export class CLASS() RendererController : public Object {
public:
    /// @param renderer renderer to configure; starts from its current debug flags and settings
    explicit RendererController(Renderer& renderer) : renderer_(renderer) {
        const DebugFlags       flags    = renderer.getDebugFlags();
        const RendererSettings settings = renderer.getSettings();
        showMeshlets           = flags.showMeshlets;
        showMeshletSpheres     = flags.showMeshletSpheres;
        drawNormals            = flags.drawNormals;
        showVertexPositionSize = flags.showVertexPositionSize;
        useDeferred            = settings.bUseDeferred;
        useHiZOcclusionCulling = settings.bUseHiZOC;
        useTaskShaderCulling   = settings.bUseTaskShaderCulling;
    }

    PROPERTY() bool showMeshlets           = false;
    PROPERTY() bool showMeshletSpheres     = false;
    PROPERTY() bool drawNormals            = false;
    PROPERTY() bool showVertexPositionSize = false;
    PROPERTY() bool useDeferred            = false;
    PROPERTY() bool useHiZOcclusionCulling = false;
    PROPERTY() bool useTaskShaderCulling   = false;

    void onTick(float) {
        renderer_.setDebugFlags(DebugFlags{
            .showMeshlets           = showMeshlets,
            .showMeshletSpheres     = showMeshletSpheres,
            .drawNormals            = drawNormals,
            .showVertexPositionSize = showVertexPositionSize,
        });
        renderer_.setSettings(RendererSettings{
            .bUseDeferred = useDeferred,
            .bUseHiZOC    = useHiZOcclusionCulling,
            .bUseTaskShaderCulling = useTaskShaderCulling,
        });
    }


    EDITOR_FUNCTION() SceneStats getSceneStats() const {
        return {static_cast<int32_t>(getScene()->getObjectsCount())};
    }

    EDITOR_FUNCTION() FrameMetrics getFrameMetrics() const { return Metrics::get().lastFrame(); }

    /// @return debug flags the renderer is drawing with
    EDITOR_FUNCTION() DebugFlags getDebugFlags() const { return renderer_.getDebugFlags(); }

    /// @return settings the renderer is drawing with
    EDITOR_FUNCTION() RendererSettings getRendererSettings() const { return renderer_.getSettings(); }

private:
    Renderer& renderer_;
};
