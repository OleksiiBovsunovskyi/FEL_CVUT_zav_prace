module;

#include <cstdint>
// Declares ::operator new for libc++ allocations in PerFrameRecord::init(); clang 22 crashes without it.
#include <new>
#include <optional>

module GpuDrawStats;

import vulkan;
import Metrics;
import VkUtil;

bool GpuDrawStats::init(VulkanContext& ctx) {
    return records_.init(ctx, "draw counters");
}

void GpuDrawStats::destroy() {
    records_.destroy();
    written_.fill(false);
}

GpuPtr<GPUDrawCounters> GpuDrawStats::beginFrame(Frame::Recording& recording,
                                                 uint32_t instanceCount) {
    const FrameInFlightIndex frameInFlight = recording.frameInFlight();
    bool& written = recording.select(written_);

    if (written) {
        if (const std::optional<GPUDrawCounters> counters = records_.read(frameInFlight)) {
            latest_ = *counters;

            FrameMetrics& metrics      = Metrics::get().current();
            metrics.instances          = static_cast<int32_t>(latest_.instances);
            metrics.instancesDrawn     = static_cast<int32_t>(latest_.instancesDrawn);
            metrics.instancesCulled    = static_cast<int32_t>(latest_.instances - latest_.instancesDrawn);
            metrics.meshletsDrawn      = static_cast<int32_t>(latest_.meshletsDrawn);
            metrics.meshletsCulled     = static_cast<int32_t>(latest_.meshletsCulled);
            metrics.trianglesSubmitted = static_cast<int32_t>(latest_.trianglesSubmitted);
            metrics.trianglesDrawn     = static_cast<int32_t>(latest_.trianglesDrawn);
        }
    }

    const GpuPtr<GPUDrawCounters> address =
        records_.write(frameInFlight, GPUDrawCounters{.instances = instanceCount});
    written = address.address != 0;
    return address;
}

void GpuDrawStats::endFrame(Frame::Recording& recording) {
    barrier(recording.commandBuffer(),
            vk::PipelineStageFlagBits2::eComputeShader |
                vk::PipelineStageFlagBits2::eMeshShaderEXT,
            vk::AccessFlagBits2::eShaderStorageWrite,
            vk::PipelineStageFlagBits2::eHost, vk::AccessFlagBits2::eHostRead);
}
