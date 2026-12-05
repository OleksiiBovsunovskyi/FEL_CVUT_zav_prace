module;

#include <cstdint>

export module GPUDepthPyramid;
/**
 * Records of the depth pyramid build.
 */

/// Mips one build_depth_pyramid workgroup builds inside its region.
export constexpr uint32_t DEPTH_PYRAMID_TILE_MIPS = 7;
/// Pyramid mip 0 texels one build_depth_pyramid workgroup covers per side.
export constexpr uint32_t DEPTH_PYRAMID_TILE = 1u << (DEPTH_PYRAMID_TILE_MIPS - 1);

export struct GPUDepthPyramidCounter {
    uint32_t finishedWorkgroups;
};
static_assert(sizeof(GPUDepthPyramidCounter) == 4);
