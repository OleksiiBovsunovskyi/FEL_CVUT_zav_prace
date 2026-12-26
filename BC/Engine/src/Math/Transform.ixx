module;
#include <algorithm>
#include <cmath>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

export module Transform;


export [[nodiscard]] glm::quat eulerDegreesToQuaternion(const glm::vec3& degrees) {
    return glm::quat(glm::radians(degrees));
}
export [[nodiscard]] glm::vec3 quaternionToEulerDegrees(const glm::quat& rotation) {
    constexpr double GIMBAL_LOCK_SINE = 0.9999999;

    const glm::dquat q(rotation);
    const double     sinY = std::clamp(2.0 * (q.w * q.y - q.z * q.x), -1.0, 1.0);
    if (std::abs(sinY) > GIMBAL_LOCK_SINE)
        return glm::vec3(glm::degrees(2.0 * std::atan2(q.x, q.w)), std::copysign(90.0, sinY), 0.0);

    return glm::vec3(glm::degrees(glm::dvec3(
        std::atan2(2.0 * (q.w * q.x + q.y * q.z), 1.0 - 2.0 * (q.x * q.x + q.y * q.y)),
        std::asin(sinY),
        std::atan2(2.0 * (q.w * q.z + q.x * q.y), 1.0 - 2.0 * (q.y * q.y + q.z * q.z)))));
}

/**
 * Placement inside its parent space.
 */
export struct Transform {
    glm::vec3 position{0.0f};
    glm::vec3 scale{1.0f};
    /// Unit quaternion.
    glm::quat rotation{1.0f, 0.0f, 0.0f, 0.0f};

    /// @return local-to-parent matrix: translation * rotation * scale.
    [[nodiscard]] glm::mat4 toMatrix() const {
        return glm::translate(glm::mat4{1.0f}, position) * glm::mat4_cast(rotation) *
               glm::scale(glm::mat4{1.0f}, scale);
    }

    /**
     * @param parent placement of the parent space in its own parent
     * @param child placement inside the parent space
     * @return placement of child in the parent's parent.
     */
    [[nodiscard]] friend Transform operator*(const Transform& parent, const Transform& child) {
        return Transform{parent.position + parent.rotation * (parent.scale * child.position),
                         parent.scale * child.scale,
                         parent.rotation * child.rotation};
    }
};

static_assert(sizeof(Transform) == 40);
