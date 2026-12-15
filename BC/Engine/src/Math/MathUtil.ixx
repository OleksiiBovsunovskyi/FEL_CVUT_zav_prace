module;

#include <cmath>
#include <cstddef>
#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

export module MathUtil;

/**
 * Point of a golden-angle spiral;
 * @param index point index, 0 is the centre
 * @param spacing distance between neighbouring points
 * @param angleOffset rotation of the whole spiral, in radians
 * @return offset of the point from the spiral centre, in the plane of the disc.
 * @note Points 0 to n-1 fit inside a disc of radius spacing * sqrt(n).
 */
export glm::vec2 goldenSpiralPoint(std::size_t index, float spacing, float angleOffset = 0.0f) {
    const float goldenAngle = glm::pi<float>() * (3.0f - std::sqrt(5.0f));
    const float i           = static_cast<float>(index);
    const float angle       = angleOffset + goldenAngle * i;
    return spacing * std::sqrt(i) * glm::vec2{std::cos(angle), std::sin(angle)};
}

/**
 * Rounds a value up to the next multiple of a power-of-two alignment.
 * @param value value to round
 * @param alignment power of two
 * @return smallest multiple of alignment that is not below value.
 */
export constexpr uint64_t alignUp(uint64_t value, uint64_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}
