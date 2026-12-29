module;
#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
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
    ++objectsRevision_.value;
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
    slots_[slot].object->onRemovingFromScene();
    ObjectSlot& stored = slots_[slot];

    std::vector<const EventCapable*> targets;
    stored.object->appendEventTargets(targets);
    subscriptions_.unsubscribe(targets);

    if (activeCamera_ && &activeCamera_->getOwner() == stored.object.get()) activeCamera_ = nullptr;
    forgetName(slot);

    /* Components unregister from the DrawList as the Object dies. */
    stored.object.reset();
    ++stored.generation;
    freeSlots_.push_back(slot);
    --liveObjectCount_;
    ++objectsRevision_.value;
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
    names_.clear();
    slotsByName_.clear();
    nextNameSuffix_.clear();
    ++objectsRevision_.value;
}

namespace {

/// "Lamp_12" -> "Lamp"; a name without a numeric _N suffix is returned whole.
std::string_view withoutNumberSuffix(std::string_view name) {
    const std::size_t underscore = name.rfind('_');
    if (underscore == std::string_view::npos || underscore + 1 == name.size()) return name;
    const std::string_view digits = name.substr(underscore + 1);
    return std::ranges::all_of(digits, [](char c) { return c >= '0' && c <= '9'; }) ?
                                                                name.substr(0, underscore)
                                                                : name;
}

} // namespace

std::string Scene::freeName(std::string_view name) {
    if (!slotsByName_.contains(name)) return std::string(name);
    const std::string base(withoutNumberSuffix(name));
    uint32_t&         suffix = nextNameSuffix_.try_emplace(base, 1).first->second;
    while (true) {
        std::string candidate = base + "_" + std::to_string(suffix++);
        if (!slotsByName_.contains(candidate)) return candidate;
    }
}

void Scene::forgetName(ObjectSlotIndex slot) {
    const auto named = names_.find(slot);
    if (named == names_.end()) return;
    slotsByName_.erase(named->second);
    names_.erase(named);
}

std::string_view Scene::setObjectName(ObjectHandle handle, std::string_view name) {
    if (!getObject(handle)) return {};
    if (getObjectName(handle) == name) return getObjectName(handle);

    ++objectsRevision_.value;
    forgetName(handle.slot);
    if (name.empty()) return {};
    std::string stored = freeName(name);
    slotsByName_.emplace(stored, handle.slot);
    return names_.emplace(handle.slot, std::move(stored)).first->second;
}

std::string_view Scene::getObjectName(ObjectHandle handle) const {
    if (!getObject(handle)) return {};
    const auto named = names_.find(handle.slot);
    return named == names_.end() ? std::string_view{} : std::string_view(named->second);
}

ObjectHandle Scene::findObject(std::string_view name) const {
    const auto named = slotsByName_.find(name);
    if (named == slotsByName_.end()) return {};
    return {named->second, slots_[named->second].generation};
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
