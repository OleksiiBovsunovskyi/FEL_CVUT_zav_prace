module;

#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

module PresentationBridge;

#define ENGINE_API extern "C" __declspec(dllexport)

namespace {

thread_local std::string tlsLastError;

} // namespace

void PresentationBridge::pushKey(unsigned char ascii, bool down) {
    std::lock_guard lock(inputMutex_);
    pendingKeys_.push_back({ascii, down});
}

void PresentationBridge::pushMouseMove(float dx, float dy) {
    std::lock_guard lock(inputMutex_);
    pendingMouse_.dx += dx;
    pendingMouse_.dy += dy;
}

void PresentationBridge::pushMouseWheel(float notches) {
    std::lock_guard lock(inputMutex_);
    pendingMouse_.wheel += notches;
}

void PresentationBridge::takeInput(std::vector<KeyReport>& keys, MouseDelta& mouse) {
    std::lock_guard lock(inputMutex_);
    keys.swap(pendingKeys_);
    pendingKeys_.clear();
    mouse         = pendingMouse_;
    pendingMouse_ = {};
}

void PresentationBridge::requestResize(vk::Extent2D extent) {
    if (extent.width == 0 || extent.height == 0) return;
    std::lock_guard lock(inputMutex_);
    requestedExtent_ = extent;
}

std::optional<vk::Extent2D> PresentationBridge::requestedExtent() const {
    std::lock_guard lock(inputMutex_);
    return requestedExtent_;
}

void PresentationBridge::requestStop() {
    {
        std::lock_guard lock(slotMutex_);
        stopRequested_ = true;
    }
    slotCv_.notify_all();
}

bool PresentationBridge::stopRequested() const {
    std::lock_guard lock(slotMutex_);
    return stopRequested_;
}

void PresentationBridge::resetSlots(uint32_t count) {
    {
        std::lock_guard lock(slotMutex_);
        freeSlots_.clear();
        for (uint32_t index = 0; index < count; ++index)
            freeSlots_.push_back({.index = index, .pendingSignal = SlotSignal::None});
        slotCount_       = count;
        targetsRejected_ = false;
    }
    slotCv_.notify_all();
}

SlotAcquisition PresentationBridge::acquireSlot() {
    std::unique_lock lock(slotMutex_);
    slotCv_.wait(lock, [this] {
        return stopRequested_ || targetsRejected_ || !freeSlots_.empty();
    });
    if (stopRequested_) return {SlotAcquisitionStatus::Stopped, {}};
    if (targetsRejected_) return {SlotAcquisitionStatus::TargetsRejected, {}};

    const AcquiredSlot slot = freeSlots_.front();
    freeSlots_.pop_front();
    return {SlotAcquisitionStatus::Acquired, slot};
}

void PresentationBridge::presentSlot(uint32_t slotIndex) {
    if (handlers_.onPresent)
        handlers_.onPresent(slotIndex);
    else
        discardSlot(slotIndex);
}

void PresentationBridge::releaseSlot(uint32_t slotIndex) {
    addFreeSlot({.index = slotIndex, .pendingSignal = SlotSignal::AvaloniaDone});
}

void PresentationBridge::discardSlot(uint32_t slotIndex) {
    addFreeSlot({.index = slotIndex, .pendingSignal = SlotSignal::RenderDone});
}

void PresentationBridge::addFreeSlot(AcquiredSlot slot) {
    {
        std::lock_guard lock(slotMutex_);
        if (slot.index >= slotCount_) return;
        freeSlots_.push_back(slot);
    }
    slotCv_.notify_one();
}

void PresentationBridge::rejectSlot(uint32_t slotIndex) {
    {
        std::lock_guard lock(slotMutex_);
        if (slotIndex >= slotCount_) return;
        targetsRejected_ = true;
    }
    slotCv_.notify_all();
}

bool PresentationBridge::targetsRejected() const {
    std::lock_guard lock(slotMutex_);
    return targetsRejected_;
}

void PresentationBridge::notifyTargetsCreated(const EngineTargetSet& targets) const {
    if (handlers_.onTargetsCreated) handlers_.onTargetsCreated(targets);
}

void PresentationBridge::notifyTargetsDestroyed() const {
    if (handlers_.onTargetsDestroyed) handlers_.onTargetsDestroyed();
}

void PresentationBridge::notifyError(const std::string& message) const {
    setLastError(message);
    if (handlers_.onError) handlers_.onError(message);
}

void PresentationBridge::notifyEngineStateUpdate(const std::string& newState) const {
    if (handlers_.onRendererStateUpdated) handlers_.onRendererStateUpdated(newState);
}

void PresentationBridge::setLastError(std::string message) {
    tlsLastError = std::move(message);
}

const char* PresentationBridge::lastError() {
    return tlsLastError.c_str();
}

//Engine API for the presentation layer
ENGINE_API void engine_release_slot(PresentationBridge* bridge, uint32_t slotIndex) {
    if (bridge) bridge->releaseSlot(slotIndex);
}

ENGINE_API void engine_discard_slot(PresentationBridge* bridge, uint32_t slotIndex) {
    if (bridge) bridge->discardSlot(slotIndex);
}

ENGINE_API void engine_reject_slot(PresentationBridge* bridge, uint32_t slotIndex) {
    if (bridge) bridge->rejectSlot(slotIndex);
}

ENGINE_API void engine_resize(PresentationBridge* bridge, uint32_t width, uint32_t height) {
    if (bridge && width > 0 && height > 0)
        bridge->requestResize({width, height});
}

ENGINE_API void engine_key(PresentationBridge* bridge, uint8_t ascii, int down) {
    if (bridge) bridge->pushKey(ascii, down != 0);
}

ENGINE_API void engine_mouse_move(PresentationBridge* bridge, float dx, float dy) {
    if (bridge) bridge->pushMouseMove(dx, dy);
}

ENGINE_API void engine_mouse_wheel(PresentationBridge* bridge, float notches) {
    if (bridge) bridge->pushMouseWheel(notches);
}

ENGINE_API const char* engine_last_error() {
    return PresentationBridge::lastError();
}

