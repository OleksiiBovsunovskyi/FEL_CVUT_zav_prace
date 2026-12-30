module;

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

export module PresentationBridge;

import vulkan;

/// Exported Win32 NT handles for one GPU-shared render target slot.
export struct EngineExternalSlotHandles {
    void*    memoryHandle;
    uint64_t memorySize;
    uint64_t memoryOffset;
    void*    renderDoneSemaphoreHandle;
    void*    avaloniaDoneSemaphoreHandle;
};

/// Set of GPU-shared target slots created for one viewport extent.
export struct EngineTargetSet {
    uint32_t                         slotCount;
    uint32_t                         width;
    uint32_t                         height;
    const EngineExternalSlotHandles* slots;
};

export struct KeyReport {
    unsigned char ascii;
    bool          down;
};

export struct MouseDelta {
    float dx = 0.0f;
    float dy = 0.0f;
    float wheel = 0.0f;
};

/// Exported semaphore of a free slot that is signalled and has no waiter yet.
export enum class SlotSignal {
    None,
    RenderDone,
    AvaloniaDone,
};

export struct AcquiredSlot {
    uint32_t   index;
    /// Semaphore the next use of the slot's image has to wait on.
    SlotSignal pendingSignal;
};

export enum class SlotAcquisitionStatus {
    Acquired,
    /// requestStop() was called.
    Stopped,
    /// The host rejected a slot of the current set; the set has to be recreated.
    TargetsRejected,
};

export struct SlotAcquisition {
    SlotAcquisitionStatus status;
    /// Valid only when status is Acquired.
    AcquiredSlot slot;
};

/**
 * Thread-safe bridge between an external UI host and the engine's render thread.
 * Owns the queued key events, accumulated mouse delta, pending resize, and slot availability.
 */
export class PresentationBridge {
public:
    /**
     * Notifications to the UI host, called on the native render thread.
     * An empty handler drops its notifications.
     */
    struct Handlers {
        /// Returns once the host has finished importing every handle; the handles are closed afterwards.
        std::function<void(const EngineTargetSet& targets)> onTargetsCreated;
        std::function<void()> onTargetsDestroyed;
        /// Empty: a presented slot is discarded at once.
        std::function<void(uint32_t slotIndex)> onPresent;
        std::function<void(const std::string& message)> onError;
        std::function<void(const std::string& newState)> onRendererStateUpdated;
    };

    explicit PresentationBridge(Handlers handlers) : handlers_(std::move(handlers)) {}

    PresentationBridge(const PresentationBridge&)            = delete;
    PresentationBridge& operator=(const PresentationBridge&) = delete;

    void pushKey(unsigned char ascii, bool down);
    void pushMouseMove(float dx, float dy);
    void pushMouseWheel(float notches);
    void takeInput(std::vector<KeyReport>& keys, MouseDelta& mouse);

    void requestResize(vk::Extent2D extent);
    [[nodiscard]] std::optional<vk::Extent2D> requestedExtent() const;

    void requestStop();
    [[nodiscard]] bool stopRequested() const;

    /**
     * Starts a new slot set
     * @param count slots in the new set.
     */
    void resetSlots(uint32_t count);
    /**
     * Blocks until a slot is free, a slot is rejected, or a stop is requested.
     * @return the slot that has been free the longest, marked in use, when status is Acquired.
     */
    [[nodiscard]] SlotAcquisition acquireSlot();
    void presentSlot(uint32_t slotIndex);
    /**
     * The host finished with a presented slot and signalled its avaloniaDone semaphore.
     * @param slotIndex slot of the current set.
     */
    void releaseSlot(uint32_t slotIndex);
    /**
     * The host skipped a presented slot;
     * @param slotIndex slot of the current set.
     */
    void discardSlot(uint32_t slotIndex);
    /**
     * The host could not consume a presented slot; its semaphores are in an unknown state.
     * @param slotIndex slot of the current set.
     */
    void rejectSlot(uint32_t slotIndex);
    /// True after rejectSlot() until resetSlots().
    [[nodiscard]] bool targetsRejected() const;

    void notifyTargetsCreated(const EngineTargetSet& targets) const;
    void notifyTargetsDestroyed() const;
    void notifyError(const std::string& message) const;

    void notifyEngineStateUpdate(const std::string& newState) const;

    static void setLastError(std::string message);
    [[nodiscard]] static const char* lastError();

private:
    void addFreeSlot(AcquiredSlot slot);

    Handlers handlers_;

    mutable std::mutex     inputMutex_;
    std::vector<KeyReport> pendingKeys_;
    MouseDelta             pendingMouse_{};
    std::optional<vk::Extent2D> requestedExtent_;

    mutable std::mutex      slotMutex_;
    std::condition_variable slotCv_;

    std::deque<AcquiredSlot> freeSlots_;
    uint32_t                slotCount_       = 0;
    bool                    stopRequested_   = false;
    bool                    targetsRejected_ = false;
};
