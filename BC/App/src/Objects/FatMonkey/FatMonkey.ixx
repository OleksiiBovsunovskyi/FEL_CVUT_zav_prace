module;
#include <memory>
#include <utility>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "ReflectionMacros.h"

export module FatMonkey;
export import VkScene;
import RenderComponent;

export class CLASS() FatMonkey : public Object {
public:
    /// @param mesh mesh the monkey renders
    explicit FatMonkey(std::shared_ptr<MultiMesh> mesh) {
        addComponent(RenderComponent(std::move(mesh)));
        Transform t = getTransform();
        t.scale = glm::vec3(6.0f);
        setTransform(t);
    }

    void onTick(float deltaSeconds) {
        Transform transform = getTransform();
        transform.rotation  = glm::normalize(
            glm::angleAxis(glm::radians(60.0f) * deltaSeconds, glm::vec3{0.0f, 0.0f, 1.0f}) *
            transform.rotation);
        setTransform(transform);
    }
};
