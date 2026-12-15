module;
#include <cstdint>
export module GPURendererConstants;

export constexpr uint32_t MAX_VERTICES  = 64;
export constexpr uint32_t MAX_TRIANGLES = 64;
/// Meshlets one task workgroup tests; one lane per meshlet.
export constexpr uint32_t TASK_GROUP_SIZE = 32;
/// Visibility-buffer drawIndex of a texel no triangle covers.
export constexpr uint32_t VISIBILITY_CLEAR = 0xFFFFFFFF;