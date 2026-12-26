module;
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "ReflectionMacros.h"

export module VkScene:Transformable;

export import Transform;

/**
 * Anything that has transforms
 *
 * Owns one transform and the notification that it changed;
 */
export class CLASS() Transformable {
public:
    Transformable() = default;
    explicit Transformable(const Transform& transform)
        : position_(transform.position), scale_(transform.scale),
          rotation_(quaternionToEulerDegrees(transform.rotation)), quaternion_(transform.rotation) {}

    /* Declared, so the implicit move operations are not suppressed by the
     * destructor below. */
    Transformable(const Transformable&)                = default;
    Transformable& operator=(const Transformable&)     = default;
    Transformable(Transformable&&) noexcept            = default;
    Transformable& operator=(Transformable&&) noexcept = default;

    [[nodiscard]] Transform getTransform() const { return {position_, scale_, quaternion_}; }

    void setTransform(const Transform& transform) {
        position_ = transform.position;
        scale_    = transform.scale;
        if (quaternion_ != transform.rotation) {
            quaternion_ = transform.rotation;
            rotation_   = quaternionToEulerDegrees(quaternion_);
        }
        onTransformChanged();
    }

protected:
    ~Transformable() = default;

    /// Anything derived from this transform is now stale.
    virtual void onTransformChanged() {}

private:
    friend ReflectionAccess;

    void onRotationChanged() {
        quaternion_ = eulerDegreesToQuaternion(rotation_);
        onTransformChanged();
    }

    PROPERTY(onTransformChanged) glm::vec3 position_{0.0f};
    PROPERTY(onTransformChanged) glm::vec3 scale_{1.0f};
    /// Editor facing euler rotation
    PROPERTY(onRotationChanged) glm::vec3 rotation_{0.0f};
    ///Rotation as quat, renderer uses quats
    glm::quat quaternion_{1.0f, 0.0f, 0.0f, 0.0f};
};
