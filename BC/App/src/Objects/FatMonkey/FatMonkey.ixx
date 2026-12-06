module;
#include <memory>
#include <utility>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "ReflectionMacros.h"

export module FatMonkey;
export import VkScene;
import RenderComponent;

export struct CLASS() Location {
    PROPERTY() float x;
    PROPERTY() float y;
    PROPERTY() float z;
};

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
        transform.position.x = location.x;
        transform.position.y = location.y;
        transform.position.z = location.z;
        setTransform(transform);

    }
    PROPERTY() Location location;

};