module;
#include <algorithm>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

module VkScene;

ObjectHandle Scene::storeObject(std::unique_ptr<Object> object) {
    ObjectSlotIndex slot;
    if (freeSlots_.empty()) {
        slot = static_cast<ObjectSlotIndex>(slots_.size());
        slots_.emplace_back();
    } else {
        slot = freeSlots_.back();
        freeSlots_.pop_back();
    }

    slots_[slot].object = std::move(object);
    ++liveObjectCount_;
    return {slot, slots_[slot].generation};
}

Object* Scene::getObject(ObjectHandle handle) const {
    if (handle.slot >= slots_.size()) return nullptr;
    const ObjectSlot& slot = slots_[handle.slot];
    return slot.generation == handle.generation ? slot.object.get() : nullptr;
}

bool Scene::removeObject(ObjectHandle handle) {
    if (!getObject(handle)) return false;

    if (broadcastDepth_ == 0) {
        destroyObject(handle.slot);
        return true;
    }

    if (std::ranges::find(pendingRemovals_, handle) == pendingRemovals_.end())
        pendingRemovals_.push_back(handle);
    return true;
}

void Scene::destroyObject(ObjectSlotIndex slot) {
    ObjectSlot& stored = slots_[slot];

    std::vector<const EventCapable*> targets;
    stored.object->appendEventTargets(targets);
    subscriptions_.unsubscribe(targets);

    if (activeCamera_ && &activeCamera_->getOwner() == stored.object.get()) activeCamera_ = nullptr;

    /* Components unregister from the DrawList as the Object dies. */
    stored.object.reset();
    ++stored.generation;
    freeSlots_.push_back(slot);
    --liveObjectCount_;
}

void Scene::destroyPendingRemovals() {
    std::vector<ObjectHandle> removals = std::move(pendingRemovals_);
    pendingRemovals_.clear();
    for (const ObjectHandle handle : removals)
        if (getObject(handle)) destroyObject(handle.slot);
}

void Scene::clearObjects() {
    /* Before the Objects die: the subscriptions are raw pointers into them. */
    subscriptions_.clear();
    activeCamera_ = nullptr;

    /* Components unregister from the DrawList as the Objects die. */
    freeSlots_.clear();
    for (ObjectSlotIndex slot = 0; slot < slots_.size(); ++slot) {
        if (slots_[slot].object) {
            slots_[slot].object.reset();
            ++slots_[slot].generation;
        }
        freeSlots_.push_back(slot);
    }
    pendingRemovals_.clear();
    liveObjectCount_ = 0;
}

/**
 * Broadcast tick event to everyone subscribed
 * @param deltaSeconds time since last tick event
 */
void Scene::tick(float deltaSeconds) {
    ++broadcastDepth_;
    subscriptions_.broadcast<TickEvent>(deltaSeconds);
    if (--broadcastDepth_ == 0) destroyPendingRemovals();
}

/**
 * Broadcast input event to everyone subscribed
 * @param event the key transition or mouse-axis delta that arrived
 */
void Scene::input(const InputEventData& event) {
    ++broadcastDepth_;
    subscriptions_.broadcast<InputEvent>(event);
    if (--broadcastDepth_ == 0) destroyPendingRemovals();
}
