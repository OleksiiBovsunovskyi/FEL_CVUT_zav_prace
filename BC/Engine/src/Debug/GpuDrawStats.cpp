module;

#include <cstdint>
// Declares ::operator new for libc++ allocations in PerFrameRecord::init(); clang 22 crashes without it.
#include <new>

module GpuDrawStats;

import vulkan;
import Metrics;

namespace {

/// GPUDrawCounters added into with atomics.
constexpr ResourceAccess DRAW_COUNTERS_WRITE{
    vk::PipelineStageFlagBits2::eComputeShader |
        vk::PipelineStageFlagBits2::eTaskShaderEXT |
        vk::PipelineStageFlagBits2::eMeshShaderEXT,
    vk::AccessFlagBits2::eShaderStorageRead |
        vk::AccessFlagBits2::eShaderStorageWrite};

} // namespace

bool GpuDrawStats::init(VulkanContext& ctx) {
    if (!records_.init(ctx, "draw counters")) return false;

    for (auto& readback : readbacks_) {
        if (!readback.init(ctx, sizeof(GPUDrawCounters),
                           vk::BufferUsageFlagBits::eTransferDst,
                           "draw counters readback")) {
            destroy();
            return false;
        }
    }
    return true;
}

void GpuDrawStats::destroy() {
    records_.destroy();
    for (auto& readback : readbacks_) readback.destroy();
    written_.fill(false);
}

GpuPtr<GPUDrawCounters> GpuDrawStats::beginFrame(Frame::Recording& recording,
                                                 uint32_t instanceCount) {
    bool& written = recording.select(written_);

    if (written) {
        const MappedSpan<GPUDrawCounters> counters =
            recording.select(readbacks_).span<GPUDrawCounters>(1);
        if (counters.host) {
            latest_ = *counters.host;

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

    written = false;
    return records_.write(recording.commandBuffer(), recording.frameInFlight(),
                          GPUDrawCounters{.instances = instanceCount}, DRAW_COUNTERS_WRITE);
}

void GpuDrawStats::endFrame(Frame::Recording& recording) {
    AllocatedBuffer<HostReadbackBuffer>& readback = recording.select(readbacks_);
    if (!readback) return;

    const vk::CommandBuffer cmd = recording.commandBuffer();
    readback.use(cmd, TRANSFER_WRITE);
    recording.select(written_) =
        records_.copyTo(cmd, recording.frameInFlight(), readback.region());
    readback.use(cmd, HOST_READ);
}
