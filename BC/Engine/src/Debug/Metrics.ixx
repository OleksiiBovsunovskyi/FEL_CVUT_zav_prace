module;

#include <cstdint>

#include "ReflectionMacros.h"

export module Metrics;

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
