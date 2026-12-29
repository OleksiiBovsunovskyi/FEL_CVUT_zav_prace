/* JSON layout of the glm property types; included in the global module fragment. */
#pragma once

#include <glaze/json.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

/// Written as [x,y,z].
template <>
struct glz::meta<glm::vec3> {
    static constexpr auto value = glz::array(&glm::vec3::x, &glm::vec3::y, &glm::vec3::z);
};

/// Written as [x,y,z,w].
template <>
struct glz::meta<glm::quat> {
    static constexpr auto value = glz::array(&glm::quat::x, &glm::quat::y, &glm::quat::z, &glm::quat::w);
};
