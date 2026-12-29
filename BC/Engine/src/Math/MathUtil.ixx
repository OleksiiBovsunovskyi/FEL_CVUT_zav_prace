module;

#include <cstdint>

export module MathUtil;

/**
 * Rounds a value up to the next multiple of a power-of-two alignment.
 * @param value value to round
 * @param alignment power of two
 * @return smallest multiple of alignment that is not below value.
 */
export constexpr uint64_t alignUp(uint64_t value, uint64_t alignment) {
    return (value + alignment - 1) & ~(alignment - 1);
}
