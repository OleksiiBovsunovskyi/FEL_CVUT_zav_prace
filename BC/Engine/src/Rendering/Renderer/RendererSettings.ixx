module;

#include "ReflectionMacros.h"

export module RendererSettings;

/// Renderer path and culling choices, applied from the next recorded frame.
export struct CLASS() RendererSettings
{
    PROPERTY() bool bUseDeferred = false;
    PROPERTY() bool bUseHiZOC    = false;
    PROPERTY() bool bUseTaskShaderCulling = false;
};
