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

            Metrics& metrics = Metrics::get();
            metrics.set("instances", latest_.instances);
            metrics.set("instances_drawn", latest_.instancesDrawn);
            metrics.set("instances_culled", latest_.instances - latest_.instancesDrawn);
            metrics.set("meshlets_drawn", latest_.meshletsDrawn);
            metrics.set("meshlets_culled", latest_.meshletsCulled);
            metrics.set("triangles_submitted", latest_.trianglesSubmitted);
            metrics.set("triangles_drawn", latest_.trianglesDrawn);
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
