module;

#include <cstdint>

#include "ReflectionMacros.h"

export module Metrics;


export struct CLASS() CpuMetrics {
    /// Release of GPU resources retired by completed submissions.
    PROPERTY() float releaseResources   = 0.0f;
    /// Host input taken and dispatched to the Scene.
    PROPERTY() float input              = 0.0f;
    /// VulkanApp::setBeforeFrameHandler() handler.
    PROPERTY() float beforeFrameHandler = 0.0f;
    PROPERTY() float sceneTick          = 0.0f;
    /// Wait for the frame-in-flight slot and for a free target image.
    PROPERTY() float waitForFrame       = 0.0f;
    /// GPU stats readback and GPUFrameData write.
    PROPERTY() float writeFrameData     = 0.0f;
    /// Upload of changed instances, recording of the scatter and draw command passes.
    PROPERTY() float prepareMeshDraw    = 0.0f;
    /// Recording of the draw passes and the depth pyramid build.
    PROPERTY() float recordPasses       = 0.0f;
    PROPERTY() float submitAndPresent   = 0.0f;
};

/// CPU milliseconds field of CpuMetrics.
export using CpuTiming = float CpuMetrics::*;

/**
 * Every per-frame measurement;
 * zero for a measurement not taken that frame.
 */
export struct CLASS() FrameMetrics {
    PROPERTY() int32_t frame = 0;

    PROPERTY() float scatterInstances  = 0.0f;
    PROPERTY() float buildDrawCommands = 0.0f;
    PROPERTY() float buildDepthPyramid = 0.0f;
    PROPERTY() float visibilityPass    = 0.0f;
    PROPERTY() float drawPass          = 0.0f;
    PROPERTY() float meshDraw          = 0.0f;
    PROPERTY() float drawCallback      = 0.0f;

    PROPERTY() CpuMetrics cpu{};

    PROPERTY() int32_t instances          = 0;
    PROPERTY() int32_t instancesDrawn     = 0;
    PROPERTY() int32_t instancesCulled    = 0;
    PROPERTY() int32_t meshletsDrawn      = 0;
    PROPERTY() int32_t meshletsCulled     = 0;
    PROPERTY() int32_t trianglesSubmitted = 0;
    PROPERTY() int32_t trianglesDrawn     = 0;
};

/// GPU milliseconds field of FrameMetrics.
export using PassTiming = float FrameMetrics::*;

/**
 * Collects the FrameMetrics of the frame being recorded.
 * Keeps the last completed frame's FrameMetrics.
 */
export class Metrics {
public:
    static Metrics& get();

    Metrics(const Metrics&)            = delete;
    Metrics& operator=(const Metrics&) = delete;

    /// @return measurements of the frame being collected
    [[nodiscard]] FrameMetrics& current() { return current_; }

    /// @return measurements of the last frame passed to Metrics::endFrame()
    [[nodiscard]] const FrameMetrics& lastFrame() const { return last_; }

    /// Keeps the collected frame as Metrics::lastFrame() and starts the next with every measurement zero.
    void endFrame();

private:
    Metrics() = default;

    FrameMetrics current_{};
    FrameMetrics last_{};
};
