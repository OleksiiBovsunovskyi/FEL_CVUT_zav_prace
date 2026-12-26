module;

#include <array>
#include <cstdint>

export module GpuDrawStats;

import AllocatedBuffer;
import Frame;
import FrameInFlightIndex;
import GPUTypes;
import PerFrameRecord;
import VulkanContext;

/**
 * Owns the GPUDrawCounters the draw shaders add into, one per frame-in-flight slot.
 * Owns the host copy each slot's counters are read from.
 */
export class GpuDrawStats {
public:
    GpuDrawStats() = default;

    GpuDrawStats(const GpuDrawStats&)            = delete;
    GpuDrawStats& operator=(const GpuDrawStats&) = delete;

    /**
     * Allocates one GPUDrawCounters and its host copy per frame-in-flight slot.
     * @param ctx supplies the device and the VMA allocator.
     * @return false on a failed allocation.
     */
    [[nodiscard]] bool init(VulkanContext& ctx);

    void destroy();

    /**
     * Publishes the counters this slot recorded and prepares for next recording
     * @param recording active frame recording.
     * @param instanceCount instances this recording submits.
     * @return the address the draw shaders add into, null before GpuDrawStats::init().
     */
    [[nodiscard]] GpuPtr<GPUDrawCounters> beginFrame(Frame::Recording& recording,
                                                     uint32_t instanceCount);

    /**
     * Copies this recording's counters to host memory, readable once it completes.
     * @param recording active frame recording, outside a render pass.
     */
    void endFrame(Frame::Recording& recording);

private:
    PerFrameRecord<GPUDrawCounters>    records_;
    /// Host copies of records_.
    std::array<AllocatedBuffer<HostReadbackBuffer>, FRAMES_IN_FLIGHT> readbacks_;
    /// Slots whose readbacks_ entry holds counters of a finished recording.
    std::array<bool, FRAMES_IN_FLIGHT> written_{};
    /// Counters of the most recently completed recording.
    GPUDrawCounters                    latest_{};
};
