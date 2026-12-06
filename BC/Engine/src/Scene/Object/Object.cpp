module;
#include <vector>

module VkScene;

void Object::flushSubscriptions() {
    if (scene_) scene_->subscriptions_.take(pendingSubscriptions_);
}

void Object::onAddedToScene(Scene& scene) {
    scene_ = &scene;

    for (auto& component : components_) component->onAddedToScene();

    flushSubscriptions();
}

void Object::appendEventTargets(std::vector<const EventCapable*>& targets) const {
    targets.push_back(this);
    for (const auto& component : components_) targets.push_back(component.get());
}
