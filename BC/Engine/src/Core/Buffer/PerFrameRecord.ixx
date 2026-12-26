module;

#include <array>

export module PerFrameRecord;

import vulkan;
import AllocatedBuffer;
import BufferTypes;
import FrameInFlightIndex;
import GPUTypes;
import Logger;
import VulkanContext;

/**
 * Owns one T in VRAM per frame-in-flight slot, written by the command buffer.
 * @note T must have the layout its shader mirror declares.
 */
export template <typename T>
class PerFrameRecord {
    static_assert(sizeof(T) % 4 == 0 && sizeof(T) <= 65536,
                  "vkCmdUpdateBuffer takes a multiple of 4 bytes, 65536 at most");

public:
    PerFrameRecord() = default;
    ~PerFrameRecord() { destroy(); }

    PerFrameRecord(const PerFrameRecord&)            = delete;
    PerFrameRecord& operator=(const PerFrameRecord&) = delete;

    /**
     * Allocates one record per frame-in-flight slot.
     * @param ctx supplies the device and the VMA allocator.
     * @param debugName name reported by VMA; 
     * @return false on a failed allocation.
     */
    [[nodiscard]] bool init(VulkanContext& ctx, const char* debugName) {
        constexpr vk::BufferUsageFlags usage =
            GPU_DATA_USAGE | vk::BufferUsageFlagBits::eTransferSrc;

        for (auto& buffer : buffers_) {
            if (!buffer.init(ctx, sizeof(T), usage, debugName)) {
                destroy();
                return false;
            }
        }
        return true;
    }

    void destroy() {
        for (auto& buffer : buffers_) buffer.destroy();
    }

    /**
     * Records the write of one slot's record.
     * @param cmd command buffer in the recording state.
     * @param frameInFlight slot the record is written into.
     * @param record value to write.
     * @param nextAccess use of the record by the commands that follow.
     * @return the record's address, null before PerFrameRecord::init().
     */
    [[nodiscard]] GpuPtr<T> write(vk::CommandBuffer cmd, FrameInFlightIndex frameInFlight,
                                  const T& record, const ResourceAccess& nextAccess) {
        AllocatedBuffer<DeviceOnlyBuffer>& buffer = frameInFlight.select(buffers_);
        if (!buffer) {
            logError("PerFrameRecord::write: no buffer to write into");
            return {};
        }
        buffer.use(cmd, TRANSFER_WRITE);
        cmd.updateBuffer(buffer.region().buffer, 0, sizeof(T), &record);
        buffer.use(cmd, nextAccess);
        return buffer.gpuAddress<T>();
    }

    /**
     * Records a copy of slot's record.
     * @param cmd command buffer in the recording state.
     * @param frameInFlight slot to copy from.
     * @param destination range of sizeof(T) bytes with eTransferDst usage.
     * @return false when nothing was recorded.
     */
    [[nodiscard]] bool copyTo(vk::CommandBuffer cmd, FrameInFlightIndex frameInFlight,
                              const BufferRegion& destination) {
        AllocatedBuffer<DeviceOnlyBuffer>& buffer = frameInFlight.select(buffers_);
        if (!buffer || !destination || destination.size != sizeof(T)) {
            logError("PerFrameRecord::copyTo: no record, or a destination of another size");
            return false;
        }
        buffer.use(cmd, TRANSFER_READ);
        const vk::BufferCopy range{0, destination.offset, sizeof(T)};
        cmd.copyBuffer(buffer.region().buffer, destination.buffer, 1, &range);
        return true;
    }

private:
    std::array<AllocatedBuffer<DeviceOnlyBuffer>, FRAMES_IN_FLIGHT> buffers_;
};
