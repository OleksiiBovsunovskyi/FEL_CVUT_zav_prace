module;
#include <cstddef>

export module GPUVisibilityPass;

import GPUPushConstants;

export struct GPUVisibilityPassPush
{
    GPUMeshDrawPushHeader draw;
};

static_assert(offsetof(GPUVisibilityPassPush, draw) == 0);
