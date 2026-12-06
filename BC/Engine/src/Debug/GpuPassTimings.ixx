module;

#include <array>
#include <cstdint>

export module GpuPassTimings;

export import Metrics;
import vulkan;
import Frame;
import FrameInFlightIndex;
import VulkanContext;

/**
 * GPU time between marks recorded into one frame's command buffer.
 * Timestamps are read back when the frame-in-flight slot is reused, so the
 * published intervals are FRAMES_IN_FLIGHT recordings old.
 */
export class GpuPassTimings {
public:
    GpuPassTimings() = default;
    ~GpuPassTimings() { destroy(); }

    GpuPassTimings(const GpuPassTimings&)            = delete;
    GpuPassTimings& operator=(const GpuPassTimings&) = delete;

    /**
     * Creates one timestamp query pool per frame-in-flight slot.
     * @param ctx supplies the device, the graphics queue family and the
     *        timestamp period.
     * @return false when the graphics queue family writes no timestamp bits or
     *         a query pool failed; marks then record nothing.
     */
    [[nodiscard]] bool init(VulkanContext& ctx);

    void destroy();

    /**
     * Publishes the intervals this slot recorded when it was last used to Metrics and
     * opens a new chain of marks.
     * @param recording active frame recording.
     * @note Records vkCmdResetQueryPool, which is illegal inside a dynamic
     *       rendering instance.
     */
    void beginFrame(Frame::Recording& recording);

    /**
     * Closes the interval that began at the previous mark.
     * @param metric FrameMetrics field the interval is published to
     */
    void mark(vk::CommandBuffer commandBuffer, PassTiming metric);

private:
    /// Marks one recording can write, the opening one included.
    static constexpr uint32_t MAX_MARKS = 8;

    struct Slot {
        vk::QueryPool pool;
        /// Field of the interval each mark closes; the opening mark's entry is null.
        std::array<PassTiming, MAX_MARKS> metrics{};
        uint32_t markCount = 0;
    };

    void publish(Slot& slot);
    /// @return false when the current slot has no free mark.
    bool writeTimestamp(vk::CommandBuffer commandBuffer);

    vk::Device device_ = nullptr;
    std::array<Slot, FRAMES_IN_FLIGHT> slots_{};
    Slot* current_ = nullptr;
    /// vk::PhysicalDeviceLimits::timestampPeriod; nanoseconds per tick.
    float nanosecondsPerTick_ = 0.0f;
};
