module;

#include <condition_variable>
#include <cstdint>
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
};

export struct AcquiredSlot {
    uint32_t index;
    bool     hasBeenPresented;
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
        std::function<void(const EngineTargetSet& targets)> onTargetsCreated;
        std::function<void()> onTargetsDestroyed;
        /// Empty: a presented slot is released at once.
        std::function<void(uint32_t slotIndex)> onPresent;
        std::function<void(const std::string& message)> onError;
        std::function<void(const std::string& newState)> onRendererStateUpdated;
    };

    explicit PresentationBridge(Handlers handlers) : handlers_(std::move(handlers)) {}

    PresentationBridge(const PresentationBridge&)            = delete;
    PresentationBridge& operator=(const PresentationBridge&) = delete;

    void pushKey(unsigned char ascii, bool down);
    void pushMouseMove(float dx, float dy);
    void takeInput(std::vector<KeyReport>& keys, MouseDelta& mouse);

    void requestResize(vk::Extent2D extent);
    [[nodiscard]] std::optional<vk::Extent2D> requestedExtent() const;

    void requestStop();
    [[nodiscard]] bool stopRequested() const;

    void resetSlots(uint32_t count);
    [[nodiscard]] std::optional<AcquiredSlot> acquireSlot();
    void presentSlot(uint32_t slotIndex);
    void releaseSlot(uint32_t slotIndex);

    void notifyTargetsCreated(const EngineTargetSet& targets) const;
    void notifyTargetsDestroyed() const;
    void notifyError(const std::string& message) const;

    void notifyEngineStateUpdate(const std::string& newState) const;

    static void setLastError(std::string message);
    [[nodiscard]] static const char* lastError();

private:
    Handlers handlers_;

    mutable std::mutex     inputMutex_;
    std::vector<KeyReport> pendingKeys_;
    MouseDelta             pendingMouse_{};
    std::optional<vk::Extent2D> requestedExtent_;

    mutable std::mutex      slotMutex_;
    std::condition_variable slotCv_;
    std::vector<bool>       slotFree_;
    std::vector<bool>       slotPresented_;
    uint32_t                nextSlot_      = 0;
    bool                    stopRequested_ = false;
};
